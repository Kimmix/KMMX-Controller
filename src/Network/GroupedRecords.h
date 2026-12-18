#pragma once
#include <cstddef>
#include <cstdint>

// Grouped BLE records: one write carries values a panel always changes together (BLE_INTERFACE.md, "Grouped records").
// Byte 0 is the record version; every field is one byte, colours are [R, G, B]. A decode either accepts the whole
// record or rejects it and leaves the output untouched. Pure code, shared by the firmware and the host tests.
namespace GroupedRecords {

constexpr uint8_t Version = 1;
constexpr size_t DisplayEffectSize = 11, LightingSize = 10, FaceStateSize = 3;
constexpr size_t MaxSize = DisplayEffectSize;
constexpr uint8_t MaxPercent = 100;

struct DisplayEffect {
    uint8_t colorMode;
    uint8_t color1[3];
    uint8_t color2[3];
    uint8_t thickness;
    uint8_t speed;
    uint8_t direction;  // 0 normal, 1 inverted
};

struct Lighting {
    uint8_t display;  // percent; the HUB75 panel uses a 0-255 drive level, see percentToDrive()
    uint8_t horn;     // percent, the user's setting
    uint8_t cheek;    // percent; the cheek LEDs use a 0-255 drive level, see percentToDrive()
    uint8_t cheekBackground[3];
    uint8_t cheekFade[3];
};

struct FaceState {
    uint8_t eye;
    uint8_t mouth;
};

inline bool hasHeader(const uint8_t* bytes, size_t size, size_t expected) {
    return bytes && size == expected && bytes[0] == Version;
}

inline void copyRgb(uint8_t* to, const uint8_t* from) {
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
}

// modeCount: colour modes the firmware draws (0..modeCount-1).
inline bool decode(const uint8_t* bytes, size_t size, uint8_t modeCount, DisplayEffect& out) {
    if (!hasHeader(bytes, size, DisplayEffectSize) || bytes[1] >= modeCount || bytes[10] > 1) return false;
    out.colorMode = bytes[1];
    copyRgb(out.color1, bytes + 2);
    copyRgb(out.color2, bytes + 5);
    out.thickness = bytes[8];
    out.speed = bytes[9];
    out.direction = bytes[10];
    return true;
}

inline void encode(const DisplayEffect& in, uint8_t bytes[DisplayEffectSize]) {
    bytes[0] = Version;
    bytes[1] = in.colorMode;
    copyRgb(bytes + 2, in.color1);
    copyRgb(bytes + 5, in.color2);
    bytes[8] = in.thickness;
    bytes[9] = in.speed;
    bytes[10] = in.direction;
}

inline bool decode(const uint8_t* bytes, size_t size, Lighting& out) {
    if (!hasHeader(bytes, size, LightingSize)) return false;
    if (bytes[1] > MaxPercent || bytes[2] > MaxPercent || bytes[3] > MaxPercent) return false;
    out.display = bytes[1];
    out.horn = bytes[2];
    out.cheek = bytes[3];
    copyRgb(out.cheekBackground, bytes + 4);
    copyRgb(out.cheekFade, bytes + 7);
    return true;
}

inline void encode(const Lighting& in, uint8_t bytes[LightingSize]) {
    bytes[0] = Version;
    bytes[1] = in.display;
    bytes[2] = in.horn;
    bytes[3] = in.cheek;
    copyRgb(bytes + 4, in.cheekBackground);
    copyRgb(bytes + 7, in.cheekFade);
}

// eyeCount / mouthCount: states the firmware knows (0..count-1); anything else is rejected.
inline bool decode(const uint8_t* bytes, size_t size, uint8_t eyeCount, uint8_t mouthCount, FaceState& out) {
    if (!hasHeader(bytes, size, FaceStateSize) || bytes[1] >= eyeCount || bytes[2] >= mouthCount) return false;
    out.eye = bytes[1];
    out.mouth = bytes[2];
    return true;
}

inline void encode(const FaceState& in, uint8_t bytes[FaceStateSize]) {
    bytes[0] = Version;
    bytes[1] = in.eye;
    bytes[2] = in.mouth;
}

// Display and cheek percent <-> 0-255 drive level, rounded both ways so every percent reads back as written.
inline uint8_t percentToDrive(uint8_t percent) {
    const unsigned clamped = percent > MaxPercent ? MaxPercent : percent;
    return uint8_t((clamped * 255u + 50u) / 100u);
}

inline uint8_t driveToPercent(uint8_t drive) {
    return uint8_t((drive * 100u + 127u) / 255u);
}

}  // namespace GroupedRecords
