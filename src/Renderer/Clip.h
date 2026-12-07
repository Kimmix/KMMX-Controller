#pragma once
#include <stdint.h>

/**
 * A pose to draw: two neighbouring frames and how far between them the pose is.
 * The display blends them per pixel, so motion stays smooth between rendered frames.
 * A plain bitmap pointer converts to a frame with no blend.
 */
struct AnimFrame {
    const uint8_t* a = nullptr;  // frame at or before the pose
    const uint8_t* b = nullptr;  // next frame
    uint8_t mix = 0;             // weight of b, 0-255

    AnimFrame() = default;
    AnimFrame(const uint8_t* frame) : a(frame), b(frame) {}
    AnimFrame(const uint8_t* from, const uint8_t* to, uint8_t weight) : a(from), b(to), mix(weight) {}

    // The closer of the two bitmaps, for consumers that need a single image (OLED mirror).
    const uint8_t* nearest() const { return mix < 128 ? a : b; }
};

/**
 * An animated bitmap strip, emitted by the bitmap generator (see src/Bitmaps/BITMAP_SPEC.md).
 * Frame 0 is the neutral pose, the last frame is the full expression, sampled at even steps.
 * The loop region runs from loopStart to the last frame (loopStart is 0 when there is no loop).
 */
struct Clip {
    const uint8_t* const* frames;
    uint16_t frameCount;
    uint16_t loopStart;

    uint16_t last() const { return frameCount > 1 ? frameCount - 1 : 0; }

    // Sample the strip at a fractional frame position (0 .. last()), clamped to the strip.
    AnimFrame at(float pose) const {
        if (frames == nullptr || frameCount == 0) return AnimFrame();
        if (pose <= 0 || frameCount == 1) return AnimFrame(frames[0]);
        if (pose >= last()) return AnimFrame(frames[last()]);

        const uint16_t index = (uint16_t)pose;
        const uint8_t mix = (uint8_t)((pose - index) * 255.0f + 0.5f);
        if (mix == 0) return AnimFrame(frames[index]);
        if (mix == 255) return AnimFrame(frames[index + 1]);
        return AnimFrame(frames[index], frames[index + 1], mix);
    }
};
