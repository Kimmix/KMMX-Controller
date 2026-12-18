#pragma once
#include <stdint.h>
#include "VectorClip.h"

// A face clip: key poses on a frame timeline, rasterized by the display (src/Vectors/VECTOR_SPEC.md).
using Clip = VectorClip;

/**
 * What the display draws for a face feature: a clip at a pose (rasterized), or a fixed bitmap pose
 * (heart, googly eye). A bitmap pointer converts implicitly.
 *
 * A clip pose can also fade out a previous shape (`from`, the points it showed, blended in by `fromWeight`) and
 * be moved and scaled as a whole (gaze, squash, breathing). All of it is applied to the points before
 * rasterizing, so the result stays one clean anti-aliased shape.
 */
struct FacePose {
    const uint8_t* bitmap = nullptr;    // set for a bitmap
    const VectorClip* shape = nullptr;  // set for a clip pose
    float pose = 0;                     // frame position on the clip's timeline; a little past either end extrapolates

    const float* from = nullptr;  // anchorCount * 6 points in pixels, same topology as `shape`
    float fromWeight = 0;         // 1 = all `from`, 0 = all the clip pose
    uint16_t fromId = 0;          // changes whenever `from` is refilled, so the display knows its cache is stale

    // Scale about (pivotX, pivotY), skew, rotate about the pivot, then move by (dx + mirroredDx, dy); pixels. dx and
    // rotate move both mirrored copies the same way on screen (the display draws the second one separately; for the
    // mouth and nose, whose halves meet at the seam, keep pivotX on the seam so the halves turn as one); mirroredDx
    // moves each the same way in its own canvas, so mirrored copies move apart or together (one raster serves both).
    float dx = 0, dy = 0, mirroredDx = 0;
    float scaleX = 1, scaleY = 1;
    float pivotX = 0, pivotY = 0;
    // Skew: each point also moves down by skewY px for every px its x lies right of pivotX (up, left of it). Small
    // values read as a rotation about the pivot; on a mirrored feature pivoting at the seam, the two halves bend
    // into a V or a peak together.
    float skewY = 0;
    float rotate = 0;  // radians, + = clockwise on screen

    FacePose() = default;
    FacePose(const uint8_t* image) : bitmap(image) {}
    FacePose(const VectorClip& clip, float at) : shape(&clip), pose(at) {}

    bool moved() const { return dx != 0 || dy != 0 || mirroredDx != 0 || scaleX != 1 || scaleY != 1 || skewY != 0 || rotate != 0; }
};

// Whether two poses draw the same pixels without rasterizing them.
inline bool samePose(const FacePose& a, const FacePose& b) {
    return a.bitmap == b.bitmap && a.shape == b.shape && a.pose == b.pose && a.from == b.from &&
           a.fromWeight == b.fromWeight && a.fromId == b.fromId && a.dx == b.dx && a.dy == b.dy && a.mirroredDx == b.mirroredDx &&
           a.scaleX == b.scaleX && a.scaleY == b.scaleY && a.pivotX == b.pivotX && a.pivotY == b.pivotY &&
           a.skewY == b.skewY && a.rotate == b.rotate;
}
