#include "KMMXController.h"
#include <cmath>
#include "esp_dsp.h"
#include "Devices/Proximity/VL6180XSensor.h"
#include "Devices/Proximity/APDS9930Sensor.h"

void KMMXController::setupSensors() {
    // Initialize I2C bus for all sensors
    Wire.begin(S3_SDA, S3_SCL);
    Wire.setClock(400000);  // Set I2C to 400kHz Fast Mode (default is 100kHz) for faster sensor reads

    // Initialize non-I2C devices (always succeed)
    statusLED.init();
    cheekPanel.configure(sideColor1RGB, sideColor2RGB, sideLEDFadeInterval);
    cheekPanel.init();

    // Initialize I2C sensors (plug-and-play - gracefully handle missing devices)
    accelerometerInitialized = initializeAccelerometer();
    boopInitialized = initializeProximitySensor();
    oledInitialized = initializeOLED();

    // Print summary of all sensor statuses
    printSensorStatus();

    // Ensure eye state starts at IDLE (prevents lingering states from previous sessions)
    eyeState.setState(EyeStateEnum::IDLE, true, 0);      // Persistent, no timeout (initial state)
    mouthState.setState(MouthStateEnum::IDLE, true, 0);  // Persistent, no timeout (initial state)

    // Initialize microphone and start viseme processing task
    mouthState.startMic();

    // Connect FXState to EyeState for automatic blushingFX rendering
    fxState.setEyeStatePtr(&eyeState);

    // Create sensor reading task on Core 1 (separate from rendering for better performance)
    // This prevents slow I2C sensors (like VL6180X) from blocking the render task
    if (xTaskCreatePinnedToCore(readSensorTask, "SensorTask", 4096, this, 2, &sensorTaskHandle, 1) != pdPASS)
        Serial.println("Sensor task creation failed");

    // Create rendering task on Core 0 (dedicated core for smooth rendering)
    // Priority 1 - lower priority since it has the whole core to itself
    if (display.isReady()) {
        commandQueue = xQueueCreateStatic(commandCapacity, sizeof(RenderCommand), commandStorage, &commandQueueStorage);
        recordApplied = xSemaphoreCreateBinaryStatic(&recordAppliedStorage);
        if (xTaskCreatePinnedToCore(renderTask, "RenderTask", 8192, this, 1, &renderTaskHandle, 0) != pdPASS)
            Serial.println("Render task creation failed");
    }

    Serial.println("=== Task Initialization Complete ===");
}

void KMMXController::readSensorTask(void* parameter) {
    KMMXController* ctrl = static_cast<KMMXController*>(parameter);
    TickType_t xLastWakeTime = xTaskGetTickCount();
    constexpr TickType_t xFrequency = pdMS_TO_TICKS(sensorUpdateInterval);

    while (true) {
        vTaskDelayUntil(&xLastWakeTime, xFrequency);

        SensorData data;

        // Update IMU sensor (reads accel + gyro, updates fusion filter)
        if (ctrl->accelerometerInitialized) {
            ctrl->accelerometer.update();  // MPU6050: read both sensors + update fusion
        }

        // Read accelerometer data (handles uninitialized state internally)
        sensors_event_t* accelEvent = ctrl->accelerometer.getSensorEvent();
        data.accelX = accelEvent->acceleration.x;
        data.accelY = accelEvent->acceleration.y;
        data.accelZ = accelEvent->acceleration.z;

        // Calculate magnitude using ESP-DSP (hardware-accelerated)
        float accelVec[3] = {data.accelX, data.accelY, data.accelZ};
        float dotProduct;
        dsps_dotprod_f32(accelVec, accelVec, &dotProduct, 3);
        data.accelMagnitude = sqrtf(dotProduct);

        // Read gyroscope and fusion data
        if (ctrl->accelerometerInitialized) {
            sensors_event_t* gyroEvent = ctrl->accelerometer.getGyroEvent();
            data.gyroX = gyroEvent->gyro.x;
            data.gyroY = gyroEvent->gyro.y;
            data.gyroZ = gyroEvent->gyro.z;

            // Calculate gyro magnitude
            float gyroVec[3] = {data.gyroX, data.gyroY, data.gyroZ};
            dsps_dotprod_f32(gyroVec, gyroVec, &dotProduct, 3);
            data.gyroMagnitude = sqrtf(dotProduct);

            // Get fused orientation angles
            ctrl->accelerometer.getFusedOrientation(data.pitch, data.roll);
            if (std::isfinite(data.pitch) && std::isfinite(data.roll)) {
                if (ctrl->recenterRequested.exchange(false)) {
                    ctrl->pitchZero = data.pitch;
                    ctrl->rollZero = data.roll;
                }
                data.pitch -= ctrl->pitchZero;
                data.roll -= ctrl->rollZero;
            }
        }
        Orientation::Snapshot orientation;
        if (ctrl->accelerometerInitialized && std::isfinite(data.pitch) &&
            std::isfinite(data.roll)) {
            orientation = {Orientation::Ready, data.pitch, data.roll};
        }
        portENTER_CRITICAL(&ctrl->orientationMux);
        ctrl->orientation = orientation;
        portEXIT_CRITICAL(&ctrl->orientationMux);

        // Read proximity (handles nullptr internally)
        data.proximity = ctrl->proximitySensor ? (ctrl->proximitySensor->read(&data.proximity), data.proximity) : 0;

        portENTER_CRITICAL(&ctrl->sensorMux);
        ctrl->sensorSnapshot = data;
        portEXIT_CRITICAL(&ctrl->sensorMux);
        if (ctrl->renderRunning.load()) {
            const RenderCommand command{nullptr, 0, data};
            xQueueSend(ctrl->commandQueue, &command, portMAX_DELAY);
        }

        // Update fan controller
        #if HAS_FAN_CONTROL
        ctrl->fan.update();
        #endif
    }
}

SensorData KMMXController::getSensorData() const {
    portENTER_CRITICAL(&sensorMux);
    const SensorData sample = sensorSnapshot;
    portEXIT_CRITICAL(&sensorMux);
    return sample;
}

void KMMXController::acceptSensor(const SensorData& sample) {
    currentSensor = sample;
    mouthState.setSensorData(sample);
    eyeState.setSensorData(sample);
    if (accelerometerInitialized && !slotMachine.isEnabled()) {
        checkIdleAndSleep(this, millis());
        checkMotionFeatures(this);
    }
}

void KMMXController::recenterOrientation() {
    recenterRequested.store(true);
}

Orientation::Snapshot KMMXController::getOrientation() {
    portENTER_CRITICAL(&orientationMux);
    const auto snapshot = orientation;
    portEXIT_CRITICAL(&orientationMux);
    return snapshot;
}

// ===========================
// Sensor Initialization
// ===========================

bool KMMXController::initializeAccelerometer() {
    Serial.println("=== Accelerometer (MPU6050) ===");

    bool success = accelerometer.setUp();
    Serial.println(success ? "✓ OK" : "✗ DISABLED - motion detection off");
    return success;
}

bool KMMXController::initializeProximitySensor() {
    Serial.println("=== Proximity Sensor ===");

    // On a cold power-up the sensor can still be booting when we first probe it,
    // and a single miss would leave booping off until the next reset. Retry briefly.
    constexpr int attempts = 5;
    constexpr unsigned long retryDelayMs = 100;
    for (int attempt = 1; attempt <= attempts; ++attempt) {
        // Try VL6180X first (more accurate)
        std::unique_ptr<VL6180XSensor> vl6180x(new VL6180XSensor());
        if (vl6180x->setup()) {
            proximitySensor = std::move(vl6180x);
            Serial.printf("✓ VL6180X OK (attempt %d)\n", attempt);
            return true;
        }

        // Fallback to APDS9930
        std::unique_ptr<APDS9930Sensor> apds(new APDS9930Sensor());
        if (apds->setup()) {
            proximitySensor = std::move(apds);
            Serial.printf("✓ APDS9930 OK (attempt %d)\n", attempt);
            return true;
        }

        if (attempt < attempts) delay(retryDelayMs);
    }

    Serial.println("✗ DISABLED - boop detection off");
    return false;
}

bool KMMXController::initializeOLED() {
    Serial.println("=== OLED Display (SSD1306) ===");
    bool success = oledDisplay.setup();
    Serial.println(success ? "✓ OK" : "✗ DISABLED - HUD off");
    return success;
}

void KMMXController::printSensorStatus() {
    const char* sensors[] = {"Accelerometer", "Proximity", "OLED"};
    const bool states[] = {accelerometerInitialized, boopInitialized, oledInitialized};
    int disabled = 0;

    Serial.println("\n=== Sensor Summary ===");
    for (int i = 0; i < 3; i++) {
        Serial.printf("%s: %s\n", sensors[i], states[i] ? "✓" : "✗");
        if (!states[i]) disabled++;
    }

    Serial.println(disabled == 0 ? "\n✓ All sensors operational" : disabled == 3 ? "\n⚠ All sensors disabled"
                                                                                 : "\n⚠ Reduced functionality");
    Serial.println("======================\n");
}
