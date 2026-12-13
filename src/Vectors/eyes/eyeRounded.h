#pragma once
// eyeRounded - vector, 32x18, 64 frames, loop from index 45, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeRoundedKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       247,   149,   198,   242,   294,    59,
       720,   141,   492,    58,   834,   182,
      1068,   328,   955,   245,  1181,   412,
      1369,   641,  1287,   516,  1358,   782,
       975,   904,  1174,   866,   775,   941,
       490,   883,   561,   931,   419,   835,
       242,   620,   309,   745,   208,   558,
       182,   408,   184,   487,   179,   329,
};
inline const VectorKey eyeRoundedKeys[] = {{0, eyeNeutralPoints}, {63, eyeRoundedKey1}};
inline const VectorClip eyeRoundedClip = {&eyeTopology, eyeRoundedKeys, 2, 64, 45};
