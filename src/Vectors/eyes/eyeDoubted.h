#pragma once
// eyeDoubted - vector, 32x18, 96 frames, loop from index 77, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeDoubtedKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       743,    30,   580,    27,   918,    33,
      1072,   261,  1022,   138,  1122,   383,
      1078,   599,  1118,   524,  1039,   674,
       950,   820,  1003,   757,   898,   882,
       719,   916,   828,   924,   611,   907,
       425,   836,   504,   888,   346,   785,
       295,   561,   294,   700,   296,   421,
       398,   188,   327,   287,   468,    90,
};
inline const VectorKey eyeDoubtedKeys[] = {{0, eyeNeutralPoints}, {95, eyeDoubtedKey1}};
inline const VectorClip eyeDoubtedClip = {&eyeTopology, eyeDoubtedKeys, 2, 96, 77};
