#pragma once
// eyeLookSharp - vector, 32x18, 64 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeLookSharpKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       319,   318,   340,   475,   299,   160,
       429,   187,   429,   187,   429,   187,
       906,   393,   667,   290,  1144,   496,
      1383,   599,  1383,   599,  1383,   599,
      1309,   680,  1427,   647,  1250,   696,
       983,   709,  1150,   708,   900,   709,
       680,   700,   800,   707,   560,   693,
       257,   668,   420,   683,   185,   661,
};
inline const VectorKey eyeLookSharpKeys[] = {{0, eyeNeutralPoints}, {63, eyeLookSharpKey1}};
inline const VectorClip eyeLookSharpClip = {&eyeTopology, eyeLookSharpKeys, 2, 64, 0};
