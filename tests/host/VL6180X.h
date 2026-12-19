#pragma once
#include <cstdint>
inline void delay(unsigned long) {}

struct VL6180X {
    enum Register {
        IDENTIFICATION__MODEL_ID, RESULT__RANGE_STATUS, SYSRANGE__VHV_RECALIBRATE,
        SYSRANGE__START, SYSTEM__INTERRUPT_CLEAR, SYSRANGE__MAX_CONVERGENCE_TIME,
        RESULT__INTERRUPT_STATUS_GPIO, RESULT__RANGE_VAL
    };
    static inline uint8_t model = 0xb4, irq = 0, distance = 0, status = 1;
    static inline int starts = 0, periodMs = 0, convergenceMs = 0;
    uint8_t last_status = 0;
    uint8_t readReg(Register reg) {
        switch (reg) {
            case IDENTIFICATION__MODEL_ID: return model;
            case RESULT__RANGE_STATUS: return status;
            case RESULT__INTERRUPT_STATUS_GPIO: return irq;
            case RESULT__RANGE_VAL: return distance;
            default: return 0;
        }
    }
    void writeReg(Register reg, uint8_t value) {
        if (reg == SYSRANGE__MAX_CONVERGENCE_TIME) convergenceMs = value;
        if (reg == SYSTEM__INTERRUPT_CLEAR) irq = 0;
    }
    void init() {}
    void configureDefault() {}
    void setTimeout(uint16_t) {}
    void readRangeSingleMillimeters() {}
    bool timeoutOccurred() { return false; }
    void startRangeContinuous(uint16_t period) { periodMs = period; ++starts; }
};
