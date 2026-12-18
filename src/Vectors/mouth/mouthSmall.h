#pragma once
// mouthSmall - vector, 50x14, 64 frames, loop from index 43, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthSmallKey1[120] = {
    // Mouth
      1523,   518,  1523,   518,  1523,   518,
      1631,   515,  1631,   515,  1631,   515,
      1650,   570,  1650,   570,  1650,   570,
      1827,   534,  1827,   534,  1827,   534,
      1991,   574,  1991,   574,  1991,   574,
      2517,   514,  2517,   514,  2517,   514,
      2724,   592,  2636,   530,  2812,   653,
      2859,   654,  2859,   654,  2859,   654,
      3006,   557,  3006,   557,  3006,   557,
      3115,   654,  3115,   654,  3115,   654,
      3200,   547,  3200,   547,  3200,   547,
      3200,   777,  3200,   777,  3200,   777,
      3115,   807,  3115,   807,  3115,   807,
      3006,   765,  3006,   765,  3006,   765,
      2843,   839,  2843,   839,  2843,   839,
      2517,   739,  2652,   707,  2512,   724,
      2410,   671,  2433,   679,  2379,   661,
      2091,   721,  2259,   802,  1929,   644,
      1650,   671,  1702,   677,  1597,   665,
      1532,   547,  1532,   547,  1532,   547,
};
inline const VectorKey mouthSmallKeys[] = {{0, mouthNeutralPoints}, {63, mouthSmallKey1}};
inline const VectorClip mouthSmallClip = {&mouthTopology, mouthSmallKeys, 2, 64, 43};
