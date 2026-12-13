#pragma once
// mouthDrooling - vector, 50x14, 96 frames, loop from index 64, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthDroolingKey1[120] = {
    // Mouth
        94,   245,    94,   245,    94,   245,
       299,   240,   299,   240,   299,   240,
       334,   313,   334,   313,   334,   313,
       670,   266,   670,   266,   670,   266,
       940,   371,   940,   371,   940,   371,
      2020,   183,  2020,   183,  2020,   183,
      2333,   313,  2167,   231,  2500,   396,
      2606,   446,  2606,   446,  2606,   446,
      2828,   230,  2828,   230,  2828,   230,
      3027,   446,  3027,   446,  3027,   446,
      3208,   275,  3208,   275,  3208,   275,
      3194,   680,  3194,   680,  3194,   680,
      3032,   720,  3032,   720,  3032,   720,
      2848,   655,  2848,   655,  2848,   655,
      2542,   744,  2542,   744,  2542,   744,
      1890,   680,  2176,   544,  1881,   660,
      1635,   465,  1678,   475,  1148,   684,
       979,   680,  1345,  1180,   793,   425,
       299,   492,   398,   500,   199,   484,
       112,   283,   112,   283,   112,   283,
};
inline const VectorKey mouthDroolingKeys[] = {{0, mouthNeutralPoints}, {95, mouthDroolingKey1}};
inline const VectorClip mouthDroolingClip = {&mouthTopology, mouthDroolingKeys, 2, 96, 64};
