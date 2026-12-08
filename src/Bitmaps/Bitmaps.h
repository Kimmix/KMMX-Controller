#pragma once
#include <Arduino.h>
#include "config.h"
#include "Renderer/Clip.h"  // generated clip headers declare Clip objects

#include "Icons.h"

#if VECTOR_FACE
// Eye and mouth clips are vector key poses, rasterized at runtime (src/Vectors/VECTOR_SPEC.md).
// The single-frame art (eyeHeart, eyeGoogly, eyePupil, ...) stays bitmap.
#include "eyes/eyeBitmap.h"
#include "mouth/mouthBitmap.h"
#include "Vectors/VectorFace.h"
#else
#include "mouth/mouthBitmaps.h"  // also includes mouth/mouthBitmap.h
#include "eyes/eyeBitmaps.h"     // also includes eyes/eyeBitmap.h

// The neutral pose each player shows before any clip plays: frame 1 of every clip of its kind.
static const uint8_t* const eyeRestFrames[] = {eyeDefault};
static const Clip eyeRestClip = {eyeRestFrames, 1, 0};
static const uint8_t* const mouthRestFrames[] = {mouthDefault1};
static const Clip mouthRestClip = {mouthRestFrames, 1, 0};
#endif
