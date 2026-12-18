#pragma once
// nose topology - 8x5, contours: Nose 5
// Generated from Faces.vectorcraft

inline const uint8_t PROGMEM noseContourSizes[] = {5};
inline const VectorTopology noseTopology = {noseContourSizes, 1, 5};

inline const int16_t PROGMEM noseNeutralPoints[30] = {
    // Nose
         0,     1,     0,     1,     0,     1,
       363,    67,   284,    15,   442,   118,
       508,   204,   508,   204,   508,   204,
       508,   319,   508,   319,   508,   319,
       267,   128,   447,   205,    81,    48,
};
inline const VectorKey noseNeutralKeys[] = {{0, noseNeutralPoints}};
inline const VectorClip noseNeutralClip = {&noseTopology, noseNeutralKeys, 1, 1, 0};
