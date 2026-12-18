#pragma once
// eyeUnimpressed - vector, 32x18, 96 frames, loop from index 67, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeUnimpressedKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       189,   119,   189,   119,   194,   119,
       592,   173,   359,   109,   709,   205,
       982,   334,   842,   255,  1121,   414,
      1406,   669,  1267,   522,  1406,   669,
      1108,   847,  1280,   770,   935,   924,
       529,   884,   716,   978,   417,   828,
       286,   670,   339,   752,   233,   587,
       190,   417,   205,   499,   161,   254,
};
inline const VectorKey eyeUnimpressedKeys[] = {{0, eyeNeutralPoints}, {95, eyeUnimpressedKey1}};
inline const VectorClip eyeUnimpressedClip = {&eyeTopology, eyeUnimpressedKeys, 2, 96, 67};
