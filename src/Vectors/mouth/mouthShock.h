#pragma once
// mouthShock - vector, 50x14, 128 frames, loop from index 86, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthShockKey1[120] = {
    // Mouth
       100,   324,   100,   324,   100,   324,
       305,   319,   305,   319,   305,   319,
       340,   393,   340,   393,   340,   393,
       640,   183,   640,   183,   640,   183,
      1005,   362,  1005,   362,  1005,   362,
      2070,    87,  2070,    87,  2070,    87,
      2326,   183,  2159,   101,  2493,   265,
      2579,   261,  2579,   261,  2579,   261,
      2817,   113,  2817,   113,  2817,   113,
      2995,   246,  2995,   246,  2995,   246,
      3197,   158,  3197,   158,  3197,   158,
      3197,   807,  3197,   807,  3197,   807,
      3035,   848,  3035,   848,  3035,   848,
      2902,   768,  2902,   768,  2902,   768,
      2551,   919,  2551,   919,  2551,   919,
      1904,   756,  2160,   713,  1895,   736,
      1719,   588,  1763,   599,  1660,   574,
       950,   807,  1269,   853,   595,   756,
       340,   604,   439,   612,   240,   596,
       118,   362,   118,   362,   118,   362,
};
inline const VectorKey mouthShockKeys[] = {{0, mouthNeutralPoints}, {127, mouthShockKey1}};
inline const VectorClip mouthShockClip = {&mouthTopology, mouthShockKeys, 2, 128, 86};
