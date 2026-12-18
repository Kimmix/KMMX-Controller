#pragma once
// eyeHeart - vector, 32x18, 64 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeHeartKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       533,    81,   300,    52,   645,    95,
       776,   263,   728,   162,   824,   162,
      1020,    81,   908,    95,  1253,    52,
      1342,   502,  1431,   285,  1313,   575,
      1205,   658,  1267,   613,  1062,   763,
       776,   974,   920,   869,   633,   869,
       348,   658,   491,   763,   286,   613,
       210,   502,   240,   575,   122,   285,
};
inline const VectorKey eyeHeartKeys[] = {{0, eyeNeutralPoints}, {63, eyeHeartKey1}};
inline const VectorClip eyeHeartClip = {&eyeTopology, eyeHeartKeys, 2, 64, 0};
