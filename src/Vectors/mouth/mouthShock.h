#pragma once
// mouthShock - vector, 50x14, 128 frames, loop from index 86, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthShockKey1[120] = {
    // Mouth
       100,   463,   100,   463,   100,   463,
       305,   459,   305,   459,   305,   459,
       340,   515,   340,   515,   340,   515,
       640,   355,   640,   355,   640,   355,
      1005,   492,  1005,   492,  1005,   492,
      2070,   281,  2070,   281,  2070,   281,
      2326,   355,  2159,   291,  2493,   418,
      2579,   414,  2579,   414,  2579,   414,
      2817,   301,  2817,   301,  2817,   301,
      2995,   403,  2995,   403,  2995,   403,
      3197,   335,  3197,   335,  3197,   335,
      3197,   833,  3197,   833,  3197,   833,
      3035,   864,  3035,   864,  3035,   864,
      2902,   803,  2902,   803,  2902,   803,
      2551,   919,  2551,   919,  2551,   919,
      1904,   794,  2160,   761,  1895,   779,
      1719,   665,  1763,   673,  1660,   655,
       950,   833,  1269,   868,   595,   794,
       340,   677,   439,   683,   240,   671,
       118,   492,   118,   492,   118,   492,
};
inline const VectorKey mouthShockKeys[] = {{0, mouthNeutralPoints}, {127, mouthShockKey1}};
inline const VectorClip mouthShockClip = {&mouthTopology, mouthShockKeys, 2, 128, 86};
