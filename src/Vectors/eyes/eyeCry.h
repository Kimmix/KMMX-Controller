#pragma once
// eyeCry - vector, 32x18, 64 frames, loop from index 48, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeCryKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       295,   186,   295,   186,   300,   186,
       664,   236,   444,   180,   775,   264,
      1045,   376,   904,   308,  1186,   444,
      1495,   660,  1339,   535,  1495,   660,
      1223,   677,  1390,   671,  1139,   680,
       929,   679,  1039,   681,   820,   677,
       574,   660,   699,   671,   323,   637,
       247,   405,   253,   518,   240,   293,
};
inline const VectorKey eyeCryKeys[] = {{0, eyeNeutralPoints}, {63, eyeCryKey1}};
inline const VectorClip eyeCryClip = {&eyeTopology, eyeCryKeys, 2, 64, 48};
