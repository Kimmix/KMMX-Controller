#pragma once
// eyeSleep - vector, 32x18, 96 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeSleepKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       152,   340,   152,   340,   311,   399,
       607,   488,   466,   448,   749,   529,
       987,   585,   878,   561,  1204,   635,
      1342,   655,  1342,   655,  1342,   655,
      1336,   676,  1336,   676,  1327,   710,
      1199,   793,  1293,   765,  1105,   821,
       694,   747,   949,   822,   437,   671,
       230,   486,   301,   569,   159,   404,
};
inline const VectorKey eyeSleepKeys[] = {{0, eyeNeutralPoints}, {95, eyeSleepKey1}};
inline const VectorClip eyeSleepClip = {&eyeTopology, eyeSleepKeys, 2, 96, 0};
