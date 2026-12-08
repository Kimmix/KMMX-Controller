#pragma once
#include <stdint.h>
#include "VectorClip.h"

// A face clip: key poses on a frame timeline, rasterized by the display (src/Vectors/VECTOR_SPEC.md).
using Clip = VectorClip;

/**
 * What the display draws for a face feature: a clip at a pose (rasterized), or a fixed bitmap pose
 * (heart, googly eye). A bitmap pointer converts implicitly.
 */
struct FacePose {
    const uint8_t* bitmap = nullptr;    // set for a bitmap
    const VectorClip* shape = nullptr;  // set for a clip pose
    float pose = 0;                     // frame position on the clip's timeline

    FacePose() = default;
    FacePose(const uint8_t* image) : bitmap(image) {}
    FacePose(const VectorClip& clip, float at) : shape(&clip), pose(at) {}
};
