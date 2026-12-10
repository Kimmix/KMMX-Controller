#pragma once
// nose topology - 8x5, contours: Nose 8
// Generated from Faces.vectorcraft

inline const uint8_t PROGMEM noseContourSizes[] = {8};
inline const VectorTopology noseTopology = {noseContourSizes, 1, 8};

inline const int16_t PROGMEM noseNeutralPoints[48] = {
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
inline const VectorKey noseNeutralKeys[] = {{0, noseNeutralPoints}};
inline const VectorClip noseNeutralClip = {&noseTopology, noseNeutralKeys, 1, 1, 0};
