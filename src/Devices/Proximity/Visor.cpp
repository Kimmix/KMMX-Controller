#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include <mutex>
#include "Visor.h"

namespace Visor {
namespace {
std::mutex mutex;
Snapshot live;
bool calibrated = false, dirty = false;
uint32_t lastSample, captureStart;
uint8_t result, captured, count, samples[80];  // 67 readings in two seconds at 30 ms, with timing margin.
enum Result { Ok, Empty, Touch, Invalid, Insufficient, SaveFailed };
constexpr char key[] = "visor";
uint16_t get16(const uint8_t* p) { return p[0] | (p[1] << 8); }
void put16(uint8_t* p, uint16_t v) { p[0] = v; p[1] = v >> 8; }

VisorSettings decode(const uint8_t* p) {
    return {p[0], p[1], get16(p+2), get16(p+4), get16(p+6)};
}
void encode(uint8_t* p) {
    const auto& s = live.settings;
    p[0] = s.empty;
    p[1] = s.touch;
    put16(p+2, s.release);
    put16(p+4, s.activation);
    put16(p+6, s.full);
}

void refresh(uint32_t now) {
    if (live.status && now - lastSample >= 300) {
        live.status = 3;
        live.proximity = 0;
    }
    if ((result == Empty || result == Touch) && now - captureStart >= 2000) {
        result = Insufficient;
        if (count >= 10) {
            std::sort(samples, samples + count);
            captured = samples[count / 2];
            result = Ok;
        }
    }
}
}

void begin() {
    Preferences prefs;
    uint8_t blob[10] = {};
    if (prefs.begin(key, true)) {
        if (prefs.getBytesLength(key) == sizeof(blob)) prefs.getBytes(key, blob, sizeof(blob));
        prefs.end();
    }
    std::lock_guard<std::mutex> guard(mutex);
    live.status = 3;
    if (blob[0] == 1 && blob[1] == 1 && decode(blob+2).valid()) {
        live.settings = decode(blob+2);
        calibrated = true;
    }
}

Snapshot snapshot() {
    std::lock_guard<std::mutex> guard(mutex);
    refresh(millis());
    return live;
}

void sample(uint8_t mm, uint8_t error, uint16_t filtered) {
    std::lock_guard<std::mutex> guard(mutex);
    lastSample = millis();
    refresh(lastSample);
    live.raw = mm;
    live.error = error;
    live.status = error || mm >= 250 ? 2 : 1;
    live.proximity = live.status == 1 ? live.settings.mapDistance(filtered, calibrated) : 0;
    if (live.status == 1 && (result == Empty || result == Touch) && count < sizeof(samples))
        samples[count++] = mm;
}

void read(uint8_t* out) {
    std::lock_guard<std::mutex> guard(mutex);
    const uint32_t now = millis();
    refresh(now);
    out[0] = 1;
    out[1] = live.status;
    out[2] = live.raw;
    out[3] = live.error;
    put16(out+4, live.proximity);
    encode(out+6);
    out[14] = result;
    out[15] = calibrated;
    put16(out+16, std::min<uint32_t>(65535, now - lastSample));
    out[18] = dirty;
    out[19] = captured;
}

void write(const uint8_t* data, size_t size) {
    std::unique_lock<std::mutex> guard(mutex);
    result = Invalid;
    if (!live.status || size < 2 || data[0] != 1 || size != (data[1] == 5 ? 10 : 2)) return;
    switch (data[1]) {
        case Empty:
        case Touch:
            captureStart = millis();
            count = captured = 0;
            result = data[1];
            return;
        case 3: {
            // BLE writes are serialized. Keep flash access off the sensor/render lock.
            uint8_t blob[10] = {1, uint8_t(calibrated)};
            encode(blob+2);
            guard.unlock();
            Preferences prefs;
            bool saved = prefs.begin(key, false) && prefs.putBytes(key, blob, sizeof(blob)) == sizeof(blob);
            prefs.end();
            guard.lock();
            if (saved) dirty = false;
            result = saved ? Ok : SaveFailed;
            return;
        }
        case 4:
        case 5: {
            const auto next = data[1] == 4 ? VisorSettings{} : decode(data+2);
            if (!next.valid()) return;
            live.settings = next;
            calibrated = data[1] == 5;
            dirty = true;
            result = Ok;
            return;
        }
    }
}
}
