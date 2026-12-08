#pragma once
#include <stdint.h>
#include "VectorClip.h"

/**
 * Draws a vector clip pose into an 8-bit coverage buffer, the same layout as a bitmap frame
 * (row-major, background 0, solid 255), so the display's bitmap path can draw it unchanged.
 *
 * The points are interpolated linearly between the two keys around the pose, curves are flattened into
 * short lines, and every line adds its exact signed area to the pixels it crosses. Coverage is the
 * clamped absolute running sum along each row: exact-area anti-aliasing, with overlapping shapes of the
 * same winding direction merged (non-zero fill).
 */
class VectorRasterizer {
public:
    static constexpr int maxWidth = 64;
    static constexpr int maxHeight = 32;

    /**
     * Fills `out` (width * height bytes) with the clip's shape at `pose`, in frame units, clamped to the clip.
     * Returns false and leaves `out` untouched for an empty clip or a canvas over maxWidth x maxHeight.
     */
    bool render(const VectorClip& clip, float pose, uint8_t* out, int width, int height);

private:
    static constexpr int stride = maxWidth + 2;    // a line at the right edge writes up to two cells past it
    static constexpr float flatness = 0.02f;       // px a flattened curve may stray from the true curve

    float cells[stride * maxHeight];
    int width = 0;
    int height = 0;

    void line(float x0, float y0, float x1, float y1);
    void span(int row, float xa, float xb, float d);
    void cubic(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3);
};
