#pragma once
#include <stdint.h>

/**
 * Vector clips, emitted by KMMX-BitmapTool-vector (see src/Vectors/VECTOR_SPEC.md).
 * A clip keeps the bitmap clip's frame timeline (frameCount, loopStart) but stores only its key poses;
 * VectorRasterizer interpolates the points between keys and fills the shape.
 */

// The contours every pose of one kind (eye, mouth) shares: same order, same anchor counts.
struct VectorTopology {
    const uint8_t* contourSizes;  // anchors per contour
    uint8_t contourCount;
    uint16_t anchorCount;         // sum of contourSizes
};

// One key pose: anchorCount * 6 values (px, py, inx, iny, outx, outy) in 1/64 px.
struct VectorKey {
    uint16_t frame;               // whole frame index on the clip timeline
    const int16_t* points;
};

struct VectorClip {
    const VectorTopology* topology;
    const VectorKey* keys;
    uint8_t keyCount;
    uint16_t frameCount;
    uint16_t loopStart;

    uint16_t last() const { return frameCount > 1 ? frameCount - 1 : 0; }
};

constexpr float vectorUnitsPerPixel = 64.0f;
