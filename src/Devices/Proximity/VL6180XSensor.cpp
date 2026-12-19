#include "VL6180XSensor.h"
#include "Visor.h"

bool VL6180XSensor::setup() {
    if (!startRanging()) return false;
    Visor::begin();
    lastReady = millis();
    return true;
}
/**
 * Wait until the sensor reports device ready and any VHV recalibration is done.
 */
bool VL6180XSensor::waitUntilReady() {
    const unsigned long start = millis();
    while (!(sensor.readReg(VL6180X::RESULT__RANGE_STATUS) & 0x01) ||
           (sensor.readReg(VL6180X::SYSRANGE__VHV_RECALIBRATE) & 0x01)) {
        if (sensor.last_status != 0 || millis() - start > READY_TIMEOUT_MS) return false;
        delay(1);
    }
    return true;
}

/**
 * Initialize the VL6180X sensor.
 */
bool VL6180XSensor::startRanging() {
    // Initialize buffer for sensor readings (via base class)
    initializeBuffer();
    sensorInitialized = false;

    // Presence is decided by the model ID, not by a ranging timeout: right after
    // power-up the first measurement is slow, and a timeout there used to
    // disable booping until the next reset.
    if (sensor.readReg(VL6180X::IDENTIFICATION__MODEL_ID) != MODEL_ID || sensor.last_status != 0) {
        return false;
    }

    // After an MCU-only reset the sensor is still ranging continuously from the
    // last run. Halt it so the setup below starts from the same idle state as a
    // cold boot (bit 0 of RESULT__RANGE_STATUS is "device ready").
    if (!(sensor.readReg(VL6180X::RESULT__RANGE_STATUS) & 0x01)) {
        sensor.writeReg(VL6180X::SYSRANGE__START, 0x01);
        if (!waitUntilReady()) return false;
    }
    sensor.writeReg(VL6180X::SYSTEM__INTERRUPT_CLEAR, 0x07);

    // Initialize sensor
    sensor.init();
    sensor.configureDefault();

    // Reduce max convergence time for faster measurements
    sensor.writeReg(VL6180X::SYSRANGE__MAX_CONVERGENCE_TIME, MAX_CONVERGENCE_MS);

    // configureDefault() starts a VHV recalibration; let it finish before ranging
    if (!waitUntilReady()) return false;

    // Warm-up reading to confirm ranging works. The first one after power-up also
    // carries calibration time, so allow far longer than one measurement.
    sensor.setTimeout(WARMUP_TIMEOUT_MS);
    sensor.readRangeSingleMillimeters();
    if (sensor.timeoutOccurred()) {
        return false;
    }

    // Let the sensor range on its own; read() only collects finished results
    sensor.startRangeContinuous(RANGE_PERIOD_MS);

    sensorInitialized = true;
    return true;
}

/**
 * Read and process data from the sensor.
 *
 * Normal reads are non-blocking. After a one-second stall the sensor task
 * retries setup with bounded ready and warm-up waits.
 * Stale data is also suppressed independently on the render task.
 */
void VL6180XSensor::read(uint16_t *proximityData) {
    const uint32_t now = millis();
    if (sensorInitialized) {
        const uint8_t irq = sensor.readReg(VL6180X::RESULT__INTERRUPT_STATUS_GPIO);
        if (!sensor.last_status && (irq & 7) == 4) {
            const uint8_t status = sensor.readReg(VL6180X::RESULT__RANGE_STATUS);
            bool ok = !sensor.last_status;
            const uint8_t mm = sensor.readReg(VL6180X::RESULT__RANGE_VAL);
            ok = ok && !sensor.last_status;
            sensor.writeReg(VL6180X::SYSTEM__INTERRUPT_CLEAR, 1);
            if (ok && !sensor.last_status) {
                const uint8_t error = status >> 4;
                if (now - lastReady >= 300 || error || mm >= 250) initializeBuffer();
                if (!error && mm < 250) addProximityToBuffer(mm);
                Visor::sample(mm, error, medianFilter());
                lastReady = now;
            }
        }
    }
    // A completed out-of-range sample is not a stalled device.
    if (now - lastReady >= 1000) {
        startRanging();
        lastReady = millis();
    }
    *proximityData = Visor::snapshot().proximity;
}
