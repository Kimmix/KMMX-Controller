#include "Network/GroupedRecords.h"
#include <cassert>
#include <cstring>
#include <vector>

using namespace GroupedRecords;
using Bytes = std::vector<uint8_t>;
constexpr uint8_t modes = 6, eyes = 14, mouths = 10;

static bool same(const uint8_t* bytes, const Bytes& expected) {
    return memcmp(bytes, expected.data(), expected.size()) == 0;
}

// Every rejection leaves the output exactly as it was.
template<typename Record, typename Decode>
static void rejects(const Bytes& bytes, Decode decode) {
    Record out;
    memset(&out, 0xA5, sizeof(out));
    Record before = out;
    assert(!decode(bytes.data(), bytes.size(), out));
    assert(memcmp(&out, &before, sizeof(out)) == 0);
}

int main() {
    // Display effect: Spiral, #FF446C, #4276FF, thickness 128, speed 200, inverted
    const Bytes effectGolden = {0x01, 0x01, 0xff, 0x44, 0x6c, 0x42, 0x76, 0xff, 0x80, 0xc8, 0x01};
    auto decodeEffect = [](const uint8_t* b, size_t n, DisplayEffect& out) { return decode(b, n, modes, out); };
    DisplayEffect effect{};
    assert(decodeEffect(effectGolden.data(), effectGolden.size(), effect));
    assert(effect.colorMode == 1 && effect.thickness == 128 && effect.speed == 200 && effect.direction == 1);
    assert(effect.color1[0] == 0xff && effect.color1[1] == 0x44 && effect.color1[2] == 0x6c);
    assert(effect.color2[0] == 0x42 && effect.color2[1] == 0x76 && effect.color2[2] == 0xff);
    uint8_t effectBytes[DisplayEffectSize];
    encode(effect, effectBytes);
    assert(same(effectBytes, effectGolden));
    {
        Bytes b = effectGolden; b[1] = 5;
        assert(decodeEffect(b.data(), b.size(), effect) && effect.colorMode == 5);  // last implemented mode
    }
    for (auto change : {std::make_pair(0, 0), std::make_pair(0, 2), std::make_pair(1, 6), std::make_pair(1, 255),
                        std::make_pair(10, 2), std::make_pair(10, 255)}) {
        Bytes b = effectGolden; b[change.first] = uint8_t(change.second);
        rejects<DisplayEffect>(b, decodeEffect);
    }
    rejects<DisplayEffect>(Bytes(effectGolden.begin(), effectGolden.end() - 1), decodeEffect);
    { Bytes b = effectGolden; b.push_back(0); rejects<DisplayEffect>(b, decodeEffect); }
    rejects<DisplayEffect>({}, decodeEffect);

    // Lighting: display 80, horn 15, cheek 15, #FF446C, #F9826C
    const Bytes lightingGolden = {0x01, 0x50, 0x0f, 0x0f, 0xff, 0x44, 0x6c, 0xf9, 0x82, 0x6c};
    auto decodeLighting = [](const uint8_t* b, size_t n, Lighting& out) { return decode(b, n, out); };
    Lighting lighting{};
    assert(decodeLighting(lightingGolden.data(), lightingGolden.size(), lighting));
    assert(lighting.display == 80 && lighting.horn == 15 && lighting.cheek == 15);
    assert(lighting.cheekBackground[0] == 0xff && lighting.cheekBackground[2] == 0x6c);
    assert(lighting.cheekFade[0] == 0xf9 && lighting.cheekFade[1] == 0x82 && lighting.cheekFade[2] == 0x6c);
    uint8_t lightingBytes[LightingSize];
    encode(lighting, lightingBytes);
    assert(same(lightingBytes, lightingGolden));
    {
        Bytes b = {1, 100, 100, 100, 0, 0, 0, 255, 255, 255};
        assert(decodeLighting(b.data(), b.size(), lighting) && lighting.display == 100);
    }
    for (int field : {1, 2, 3}) {
        Bytes b = lightingGolden; b[field] = 101;
        rejects<Lighting>(b, decodeLighting);
    }
    { Bytes b = lightingGolden; b[0] = 2; rejects<Lighting>(b, decodeLighting); }
    rejects<Lighting>(Bytes(lightingGolden.begin(), lightingGolden.end() - 1), decodeLighting);
    { Bytes b = lightingGolden; b.push_back(0); rejects<Lighting>(b, decodeLighting); }

    // Face state: eye 2, mouth 3
    const Bytes faceGolden = {0x01, 0x02, 0x03};
    auto decodeFace = [](const uint8_t* b, size_t n, FaceState& out) { return decode(b, n, eyes, mouths, out); };
    FaceState face{};
    assert(decodeFace(faceGolden.data(), faceGolden.size(), face) && face.eye == 2 && face.mouth == 3);
    uint8_t faceBytes[FaceStateSize];
    encode(face, faceBytes);
    assert(same(faceBytes, faceGolden));
    { Bytes b = {1, 13, 9}; assert(decodeFace(b.data(), b.size(), face) && face.eye == 13 && face.mouth == 9); }
    { Bytes b = {1, 0, 0}; assert(decodeFace(b.data(), b.size(), face) && face.eye == 0 && face.mouth == 0); }
    rejects<FaceState>({1, 14, 0}, decodeFace);
    rejects<FaceState>({1, 0, 10}, decodeFace);
    rejects<FaceState>({0, 2, 3}, decodeFace);
    rejects<FaceState>({1, 2}, decodeFace);
    rejects<FaceState>({1, 2, 3, 0}, decodeFace);

    // Display and cheek percent <-> drive level: rounded, and every percent reads back as written
    assert(percentToDrive(0) == 0 && percentToDrive(100) == 255 && percentToDrive(15) == 38 && percentToDrive(1) == 3);
    assert(driveToPercent(0) == 0 && driveToPercent(255) == 100 && driveToPercent(38) == 15);
    for (unsigned percent = 0; percent <= 100; ++percent) assert(driveToPercent(percentToDrive(uint8_t(percent))) == percent);
    for (unsigned drive = 0; drive <= 255; ++drive) assert(driveToPercent(uint8_t(drive)) <= 100);
}
