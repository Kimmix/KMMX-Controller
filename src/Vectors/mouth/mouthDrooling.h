#pragma once
// mouthDrooling - vector, 50x14, 96 frames, loop from index 64, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthDroolingKey1[120] = {
    // Mouth
        94,   351,    94,   351,    94,   351,
       299,   346,   299,   346,   299,   346,
       334,   408,   334,   408,   334,   408,
       670,   368,   670,   368,   670,   368,
       940,   456,   940,   456,   940,   456,
      2020,   299,  2020,   299,  2020,   299,
      2333,   408,  2167,   339,  2500,   477,
      2606,   519,  2606,   519,  2606,   519,
      2828,   338,  2828,   338,  2828,   338,
      3027,   519,  3027,   519,  3027,   519,
      3208,   376,  3208,   376,  3208,   376,
      3194,   715,  3194,   715,  3194,   715,
      3032,   749,  3032,   749,  3032,   749,
      2848,   694,  2848,   694,  2848,   694,
      2542,   769,  2542,   769,  2542,   769,
      1890,   715,  2176,   601,  1881,   699,
      1635,   535,  1678,   544,  1148,   718,
       979,   715,  1345,  1133,   793,   502,
       299,   558,   398,   564,   199,   551,
       112,   383,   112,   383,   112,   383,
};
inline const VectorKey mouthDroolingKeys[] = {{0, mouthNeutralPoints}, {95, mouthDroolingKey1}};
inline const VectorClip mouthDroolingClip = {&mouthTopology, mouthDroolingKeys, 2, 96, 64};
