#pragma once
// eyeArrow - vector, 32x18, 96 frames, loop from index 62, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeArrowKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       281,   224,   281,   224,   281,   224,
       395,   109,   395,   109,   395,   109,
      1432,   654,  1432,   654,  1432,   654,
      1357,   775,  1357,   775,  1357,   775,
       204,   555,   204,   555,   204,   555,
       312,   460,   312,   460,   312,   460,
      1148,   655,  1148,   655,  1148,   655,
      1100,   560,  1100,   560,  1100,   560,
};
inline const VectorKey eyeArrowKeys[] = {{0, eyeNeutralPoints}, {95, eyeArrowKey1}};
inline const VectorClip eyeArrowClip = {&eyeTopology, eyeArrowKeys, 2, 96, 62};
