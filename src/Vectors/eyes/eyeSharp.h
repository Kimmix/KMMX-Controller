#pragma once
// eyeSharp - vector, 32x18, 64 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeSharpKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       162,   119,   162,   119,   167,   119,
       565,   173,   332,   109,   682,   205,
       955,   334,   816,   255,  1095,   414,
      1379,   669,  1240,   522,  1379,   669,
      1082,   654,  1257,   669,   995,   646,
       791,   618,   895,   635,   686,   601,
       475,   548,   578,   578,   344,   510,
       221,   305,   266,   403,   175,   207,
};
inline const VectorKey eyeSharpKeys[] = {{0, eyeNeutralPoints}, {63, eyeSharpKey1}};
inline const VectorClip eyeSharpClip = {&eyeTopology, eyeSharpKeys, 2, 64, 0};
