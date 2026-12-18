#pragma once
// eyeAngry - vector, 32x18, 32 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeAngryKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       172,    47,   135,   190,   172,    47,
       370,   141,   251,    85,   489,   198,
       810,   348,   649,   273,   972,   423,
      1263,   554,  1136,   498,  1390,   610,
      1497,   646,  1481,   647,  1560,   640,
      1004,   911,  1004,   911,  1004,   911,
       671,   853,   842,   888,   500,   818,
       283,   720,   320,   770,   209,   619,
};
inline const VectorKey eyeAngryKeys[] = {{0, eyeNeutralPoints}, {31, eyeAngryKey1}};
inline const VectorClip eyeAngryClip = {&eyeTopology, eyeAngryKeys, 2, 32, 0};
