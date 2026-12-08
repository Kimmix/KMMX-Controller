#pragma once
// nose topology - 8x5, contours: Nose 8
// Generated from Faces.vectorcraft

static const uint8_t PROGMEM noseContourSizes[] = {8};
static const VectorTopology noseTopology = {noseContourSizes, 1, 8};

static const int16_t PROGMEM noseNeutralPoints[48] = {
    // Nose
        16,     0,    16,     0,    16,     0,
       227,     0,   227,     0,   227,     0,
       432,    83,   432,    83,   432,    83,
       512,   154,   512,   154,   512,   154,
       512,   320,   512,   320,   512,   320,
       451,   310,   451,   310,   451,   310,
       301,   138,   301,   138,   301,   138,
       157,   125,   157,   125,   157,   125,
};
static const VectorKey noseNeutralKeys[] = {{0, noseNeutralPoints}};
static const VectorClip noseNeutralClip = {&noseTopology, noseNeutralKeys, 1, 1, 0};
