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
 * - Continuous ranging with non-blocking reads (30 ms period, ~33.3 Hz)
 */
class VL6180XSensor : public BaseProximitySensor {
   private:
    VL6180X sensor;

    // ST AN4545: 90% of the ranging period must exceed the convergence
    // budget plus 5 ms of overhead. The sensor uses 10 ms period steps.
    static constexpr uint16_t RANGE_PERIOD_MS = 30;
    static constexpr uint8_t MAX_CONVERGENCE_MS = 20;
    static_assert(RANGE_PERIOD_MS % 10 == 0 && 9 * RANGE_PERIOD_MS > 10 * (MAX_CONVERGENCE_MS + 5),
                  "Invalid VL6180X continuous ranging timing");

    static constexpr uint8_t MODEL_ID = 0xB4;               // IDENTIFICATION__MODEL_ID value
    static constexpr unsigned long READY_TIMEOUT_MS = 200;   // Wait for device ready / VHV recalibration
    static constexpr uint16_t WARMUP_TIMEOUT_MS = 300;       // First range after power-up includes calibration

    /** Wait until the sensor is idle and not recalibrating. */
    bool waitUntilReady();

    bool startRanging();
    uint32_t lastReady = 0;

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
