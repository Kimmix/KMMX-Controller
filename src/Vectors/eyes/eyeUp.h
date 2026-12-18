#pragma once
// eyeUp - vector, 32x18, 32 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeUpKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       195,   185,   195,   185,   200,   185,
       672,   118,   414,    99,   801,   127,
      1072,   250,   941,   163,  1202,   336,
      1412,   684,  1322,   473,  1412,   684,
      1114,   845,  1286,   775,   941,   915,
       535,   879,   722,   964,   423,   828,
       292,   684,   345,   759,   239,   609,
       196,   455,   211,   529,   167,   307,
};
inline const VectorKey eyeUpKeys[] = {{0, eyeNeutralPoints}, {31, eyeUpKey1}};
inline const VectorClip eyeUpClip = {&eyeTopology, eyeUpKeys, 2, 32, 0};
