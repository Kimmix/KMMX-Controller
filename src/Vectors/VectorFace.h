#pragma once
// VECTOR_FACE builds: the face clips under their bitmap names (eyeSmileClip, mouthAHClip, ...), played from the
// generated vector clips, so EyeState, MouthState and Viseme need no changes. Hand-written: a clip added to
// Faces.vectorcraft needs its line here as well as its generated header.
#include "Renderer/Clip.h"
#include "eyes/eyeVectors.h"
#include "mouth/mouthVectors.h"

#define VECTOR_FACE_CLIP(name) static const Clip name##Clip = Clip::of(name##VClip);

VECTOR_FACE_CLIP(eyeBlink)
VECTOR_FACE_CLIP(eyeSleep)
VECTOR_FACE_CLIP(eyeUp)
VECTOR_FACE_CLIP(eyeLookSharp)
VECTOR_FACE_CLIP(eyeArrow)
VECTOR_FACE_CLIP(eyeCircle)
VECTOR_FACE_CLIP(eyeSmile)
VECTOR_FACE_CLIP(eyeAngry)
VECTOR_FACE_CLIP(eyeSharp)
VECTOR_FACE_CLIP(eyeSad)
VECTOR_FACE_CLIP(eyeCry)
VECTOR_FACE_CLIP(eyeDoubted)
VECTOR_FACE_CLIP(eyeRounded)
VECTOR_FACE_CLIP(eyeGiggle)
VECTOR_FACE_CLIP(eyeUnimpressed)

VECTOR_FACE_CLIP(mouthDefault)
VECTOR_FACE_CLIP(mouthAH)
VECTOR_FACE_CLIP(mouthEE)
VECTOR_FACE_CLIP(mouthOH)
VECTOR_FACE_CLIP(mouthOO)
VECTOR_FACE_CLIP(mouthTH)
VECTOR_FACE_CLIP(mouthWah)
VECTOR_FACE_CLIP(mouthEh)
VECTOR_FACE_CLIP(mouthPout)
VECTOR_FACE_CLIP(mouthAngry)
VECTOR_FACE_CLIP(mouthShock)
VECTOR_FACE_CLIP(mouthWorry)
VECTOR_FACE_CLIP(mouthDrooling)
VECTOR_FACE_CLIP(mouthLower)
VECTOR_FACE_CLIP(mouthSmall)

#undef VECTOR_FACE_CLIP

// The neutral pose each player shows before any clip plays.
static const Clip eyeRestClip = Clip::of(eyeNeutralClip);
static const Clip mouthRestClip = Clip::of(mouthNeutralClip);
