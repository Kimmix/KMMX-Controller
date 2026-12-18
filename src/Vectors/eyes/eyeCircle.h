#pragma once
// eyeCircle - vector, 32x18, 96 frames, loop from index 77, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeCircleKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
      1157,   792,  1157,   792,  1024,  1000,
       491,   842,   727,   970,   255,   715,
       188,   309,    79,   490,   296,   130,
       857,   254,   607,   143,  1106,   366,
      1157,   792,  1294,   576,  1157,   792,
      1092,   758,  1092,   758,  1325,   415,
       250,   349,   417,    66,    90,   620,
      1092,   758,   869,  1086,  1092,   758,
};
inline const VectorKey eyeCircleKeys[] = {{0, eyeNeutralPoints}, {95, eyeCircleKey1}};
inline const VectorClip eyeCircleClip = {&eyeTopology, eyeCircleKeys, 2, 96, 77};
