#pragma once
// mouthLower - vector, 50x14, 64 frames, loop from index 43, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthLowerKey1[120] = {
    // Mouth
        88,   487,    88,   487,    88,   487,
       284,   465,   284,   465,   284,   465,
       319,   538,   319,   538,   319,   538,
      1021,   487,  1021,   487,  1021,   487,
      1281,   645,  1281,   645,  1281,   645,
      2023,   548,  2023,   548,  2023,   548,
      2328,   604,  2161,   522,  2495,   686,
      2576,   691,  2576,   691,  2576,   691,
      2809,   604,  2809,   604,  2809,   604,
      2994,   691,  2994,   691,  2994,   691,
      3194,   645,  3194,   645,  3194,   645,
      3198,   848,  3198,   848,  3198,   848,
      3018,   875,  3018,   875,  3018,   875,
      2884,   795,  2884,   795,  2884,   795,
      2550,   881,  2550,   881,  2550,   881,
      1904,   718,  2160,   676,  1894,   698,
      1691,   674,  1735,   684,  1631,   660,
      1098,   695,  1388,   836,   807,   554,
       297,   691,   396,   699,   197,   683,
       106,   526,   106,   526,   106,   526,
};
inline const VectorKey mouthLowerKeys[] = {{0, mouthNeutralPoints}, {63, mouthLowerKey1}};
inline const VectorClip mouthLowerClip = {&mouthTopology, mouthLowerKeys, 2, 64, 43};
