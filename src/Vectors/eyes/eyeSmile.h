#pragma once
// eyeSmile - vector, 32x18, 128 frames, loop from index 102, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeSmileKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       138,   467,   248,   477,   138,   467,
       619,   291,   357,   315,   750,   280,
      1022,   388,   892,   300,  1087,   432,
      1206,   574,  1150,   492,  1263,   656,
      1356,   888,  1314,   759,  1194,   830,
       957,   662,  1110,   744,   880,   622,
       655,   549,   786,   582,   590,   532,
       430,   502,   516,   516,   345,   488,
};
inline const VectorKey eyeSmileKeys[] = {{0, eyeNeutralPoints}, {127, eyeSmileKey1}};
inline const VectorClip eyeSmileClip = {&eyeTopology, eyeSmileKeys, 2, 128, 102};
