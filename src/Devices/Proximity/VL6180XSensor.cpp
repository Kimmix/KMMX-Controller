#include "VL6180XSensor.h"
#include "Utils/Utils.h"  // Use shared utility functions

/**
 * Normalize distance reading to 0-1023 range.
 *
 * The VL6180X returns distance in millimeters (0-200mm typical range).
 * We need to invert this (closer = higher value) and map to 0-1023.
 */
uint16_t VL6180XSensor::normalizeDistance(uint8_t distanceMm) {
    // Check for error readings (VL6180X returns 255 for errors)
    if (distanceMm >= VL6180X_ERROR_THRESHOLD) {
        return 0;  // No valid object detected
    }

    // Filter out readings that are too close (likely sensor noise or object touching sensor)
    if (distanceMm < VL6180X_MIN_RANGE) {
        // Very close readings map to maximum proximity (1023)
        return 1023;
    }

    // Filter out readings beyond max range
    if (distanceMm > VL6180X_MAX_RANGE) {
        return 0;  // Too far, no object detected
    }

    // Invert the distance (closer = higher value) and map to 0-1023
    // When distance is VL6180X_MIN_RANGE (50mm), output should be 1023
    // When distance is VL6180X_MAX_RANGE (200mm), output should be 0
    uint16_t invertedDistance = VL6180X_MAX_RANGE - distanceMm;

    // Map from [0, VL6180X_MAX_RANGE - VL6180X_MIN_RANGE] to [0, 1023]
    // Use optimized fastMap from Utils
    uint16_t normalized = fastMap<uint16_t>(invertedDistance, 0, VL6180X_MAX_RANGE - VL6180X_MIN_RANGE, 0, 1023);

    return normalized;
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
bool VL6180XSensor::setup() {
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
    sensor.writeReg(VL6180X::SYSRANGE__MAX_CONVERGENCE_TIME, 30);  // 30ms max (default is 49ms)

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
 * Non-blocking: the sensor ranges continuously in the background, so this only
 * checks the "new sample ready" flag (one register read) and collects the result
 * when there is one. Otherwise the last filtered value is returned.
 */
void VL6180XSensor::read(uint16_t *proximityData) {
    if (!sensorInitialized) {
        // Return safe default value (no object nearby) if sensor not initialized
        *proximityData = 0;
        return;
    }

    // Bits 2:0 == 0b100 means a new range sample is ready
    if ((sensor.readReg(VL6180X::RESULT__INTERRUPT_STATUS_GPIO) & 0x07) != 0x04) {
        *proximityData = cachedProximity;
        return;
    }

    const uint8_t distance = sensor.readReg(VL6180X::RESULT__RANGE_VAL);
    sensor.writeReg(VL6180X::SYSTEM__INTERRUPT_CLEAR, 0x01);

    // Normalize distance to 0-1023 range
    uint16_t normalized = normalizeDistance(distance);

    // Add to buffer and apply median filter (via base class)
    addProximityToBuffer(normalized);
    cachedProximity = medianFilter();
    *proximityData = cachedProximity;
}
