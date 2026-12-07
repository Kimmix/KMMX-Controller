#pragma once

#include <VL6180X.h>
#include "config.h"
#include "BaseProximitySensor.h"

/**
 * VL6180X Time-of-Flight (ToF) proximity sensor driver.
 *
 * This class implements the BaseProximitySensor interface for the VL6180X ToF sensor.
 * The VL6180X provides accurate distance measurements up to ~200mm using time-of-flight
 * technology. The sensor output is normalized to a 0-1023 range for compatibility with
 * the existing boop detection logic.
 *
 * Key features:
 * - Time-of-Flight (ToF) technology for accurate ranging
 * - Typical range: 0-200mm (with configurable scaling)
 * - Median filtering for noise rejection (via base class)
 * - Automatic normalization to 0-1023 range
 * - I2C communication (default address 0x29)
 * - Continuous ranging with non-blocking reads (~50ms update rate)
 */
class VL6180XSensor : public BaseProximitySensor {
   private:
    VL6180X sensor;

    // Constants for sensor data processing
    static constexpr uint8_t VL6180X_MAX_RANGE = 200;      // Maximum reliable range in mm
    static constexpr uint8_t VL6180X_MIN_RANGE = 50;        // Minimum valid range in mm (ignore very close readings)
    static constexpr uint8_t VL6180X_ERROR_THRESHOLD = 250; // Values above this are errors

    // Continuous ranging period. Must exceed one measurement (30ms max convergence
    // set in setup() plus readout), so the sensor never blocks the sensor task.
    static constexpr uint16_t RANGE_PERIOD_MS = 50;

    static constexpr uint8_t MODEL_ID = 0xB4;               // IDENTIFICATION__MODEL_ID value
    static constexpr unsigned long READY_TIMEOUT_MS = 200;   // Wait for device ready / VHV recalibration
    static constexpr uint16_t WARMUP_TIMEOUT_MS = 300;       // First range after power-up includes calibration

    /** Wait until the sensor is idle and not recalibrating. */
    bool waitUntilReady();

    /**
     * Normalize distance reading to 0-1023 range.
     *
     * The VL6180X returns distance in millimeters. We need to:
     * 1. Filter out invalid readings (errors, out of range)
     * 2. Invert the reading (closer = higher value)
     * 3. Map to 0-1023 range for boop compatibility
     *
     * @param distanceMm The raw distance reading in millimeters
     * @return Normalized proximity value (0 = far/no object, 1023 = very close)
     */
    uint16_t normalizeDistance(uint8_t distanceMm);

   public:
    /**
     * Initialize the VL6180X sensor.
     *
     * @return true if initialization was successful
     */
    bool setup() override;

    /**
     * Read and process data from the sensor.
     *
     * Gets the current distance reading, applies filtering, and normalizes
     * to 0-1023 range for compatibility with boop detection logic.
     *
     * @param proximityData Pointer to store the processed proximity data
     */
    void read(uint16_t *proximityData) override;

    /**
     * Check if the sensor is initialized.
     *
     * @return true if the sensor is initialized
     */
    bool isInitialized() const override { return sensorInitialized; }
};
