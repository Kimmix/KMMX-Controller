#pragma once
// eyeSad - vector, 32x18, 32 frames, loop from index 19, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeSadKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       192,   184,   155,   274,   227,    98,
       641,   302,   564,   271,   805,   366,
      1128,   343,   954,   343,  1293,   343,
      1558,   461,  1428,   345,  1823,   696,
      1538,   723,  2070,   582,  1431,   751,
      1115,   854,  1218,   853,   995,   855,
       746,   855,   865,   863,   548,   842,
       310,   621,   462,   737,   239,   567,
};
inline const VectorKey eyeSadKeys[] = {{0, eyeNeutralPoints}, {31, eyeSadKey1}};
inline const VectorClip eyeSadClip = {&eyeTopology, eyeSadKeys, 2, 32, 19};
