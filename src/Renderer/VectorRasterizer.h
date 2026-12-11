#pragma once
#include <stdint.h>
#include "Clip.h"

// Where a fitted render landed in its canvas: top-left corner and size, in pixels. 0 x 0: nothing in the canvas.
struct RasterBox {
    int x = 0, y = 0, width = 0, height = 0;
};

/**
 * Draws a vector clip pose into an 8-bit coverage buffer, the same layout as a bitmap frame
 * (row-major, background 0, solid 255), so the display's bitmap path can draw it unchanged.
 *
 * The points are interpolated linearly between the two keys around the pose (a pose a little past either end
 * extrapolates the end segment, for overshoot), blended with a fading previous shape and moved or scaled as
 * the FacePose says. Then curves are flattened into
 * short lines, and every line adds its exact signed area to the pixels it crosses. Coverage is the
 * clamped absolute running sum along each row: exact-area anti-aliasing, with overlapping shapes of the
 * same winding direction merged (non-zero fill).
 */
class VectorRasterizer {
public:
    static constexpr int maxWidth = 64;
    static constexpr int maxHeight = 32;
    static constexpr int maxAnchors = 128;  // per clip, all contours together
    // How far past its first or last key a pose may extrapolate, as a share of that end segment.
    static constexpr float maxOvershoot = 0.25f;

    /**
     * Fills `out` (width * height bytes) with the pose's shape. Returns false and leaves `out` untouched for a
     * pose without a clip, an empty clip, more than maxAnchors anchors, or a canvas over maxWidth x maxHeight.
     */
    bool render(const FacePose& pose, uint8_t* out, int width, int height);
    bool render(const VectorClip& clip, float pose, uint8_t* out, int width, int height) {
        return render(FacePose(clip, pose), out, width, height);
    }

    /**
     * The clip's points at `pose`, in pixels (anchorCount * 6 values), mixed into `out`: out = sampled * (1 - keep)
     * + out * keep. keep = 0 overwrites `out` without reading it. False for an empty clip or too many anchors.
     */
    static bool sample(const VectorClip& clip, float pose, float* out, float keep = 0);

    /**
     * Like render, but only into the pose's own box: the smallest whole-pixel box around its points (curve
     * handles included, which bound the curves), clipped to a canvasWidth x canvasHeight canvas of any size, and to
     * maxWidth x maxHeight from its top left. Fills `out` with box.width * box.height bytes, so the work follows the
     * shape's size, not the canvas's. A shape partly off the canvas is clipped; one wholly off it gives an empty box.
     * False for an empty clip or too many anchors.
     */
    bool renderFitted(const FacePose& pose, uint8_t* out, int canvasWidth, int canvasHeight, RasterBox& box);

    // Where the pose's whole-shape transform (scale, skew, rotate, move) puts a point of its clip, in pixels.
    static void transformPoint(const FacePose& pose, float& x, float& y);

    /**
     * Joins a feature's two halves into one screen bitmap: `left` as drawn, plus `right`, rasterized in its own
     * mirrored canvas, where canvas column x lands on screen at 2 * seamX - 1 - x. Overlapping coverage adds, so
     * where the halves meet off a pixel boundary (moved or turned) their edges still sum to a solid line. Fills
     * `out` (at most `capacity` bytes) and returns its box on screen; empty if both halves are, or it won't fit.
     */
    static RasterBox mergeMirrored(const uint8_t* left, const RasterBox& leftBox, const uint8_t* right, const RasterBox& rightBox,
                                   int seamX, uint8_t* out, int capacity);

private:
    static constexpr int stride = maxWidth + 2;    // a line at the right edge writes up to two cells past it
    static constexpr float flatness = 0.02f;       // px a flattened curve may stray from the true curve

    // Signed area per pixel, full coverage = coverageUnit; integers keep the per-pixel pass single-cycle.
    static constexpr float coverageUnit = 65280.0f;  // 255 << 8, so a pixel is (|sum| + 128) >> 8
    int32_t cells[stride * maxHeight];
    float points[maxAnchors * 6];  // the pose's interpolated anchors, in pixels
    int width = 0;
    int height = 0;
    const VectorTopology* topology = nullptr;  // the prepared pose's

    bool prepare(const FacePose& pose);  // the pose's points into `points`, moved and scaled
    void fill(uint8_t* out);             // `points` into `out`, width x height
    void line(float x0, float y0, float x1, float y1);
    void span(int row, float xa, float xb, float d, float slope);
    void cubic(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3);
};
