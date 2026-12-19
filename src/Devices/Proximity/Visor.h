#pragma once
#include <stdint.h>
#include <stddef.h>

struct VisorSettings {
    uint8_t empty = 200, touch = 50;
    uint16_t release = 80, activation = 150, full = 900;

    bool valid() const {
        return empty <= 249 && empty >= touch + 5 && release < activation &&
               activation < full && full <= 1022;
    }
    uint16_t mapDistance(uint16_t mm, bool calibrated) const {
        if (mm >= empty) return 0;
        if (!calibrated && mm <= touch) return 1023;
        // Leave headroom for an unusually close reading, including touch jitter.
        if (mm + 5 <= touch) return 1023;
        if (mm <= touch) return 1022;
        return (empty - mm) * (calibrated ? 1022 : 1023) / (empty - touch);
    }
};

namespace Visor {
struct Snapshot {
    VisorSettings settings;
    uint16_t proximity = 0;
    uint8_t status = 0, raw = 255, error = 0;
};
void begin();
Snapshot snapshot();
void sample(uint8_t mm, uint8_t error, uint16_t filtered);
void read(uint8_t* out);
void write(const uint8_t* data, size_t size);
}
