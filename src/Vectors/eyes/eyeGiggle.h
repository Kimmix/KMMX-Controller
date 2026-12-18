#pragma once
// eyeGiggle - vector, 32x18, 64 frames, loop from index 48, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeGiggleKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       646,   114,   587,    91,   708,   138,
      1008,   363,   863,   250,  1154,   476,
      1320,   615,  1291,   589,  1367,   658,
      1278,   759,  1278,   759,  1151,   722,
       907,   687,  1026,   700,   789,   674,
       581,   664,   678,   669,   385,   654,
       202,   571,   243,   645,   174,   522,
       359,   288,   256,   396,   462,   180,
};
inline const VectorKey eyeGiggleKeys[] = {{0, eyeNeutralPoints}, {63, eyeGiggleKey1}};
inline const VectorClip eyeGiggleClip = {&eyeTopology, eyeGiggleKeys, 2, 64, 48};
