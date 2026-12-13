#pragma once
// mouthPout - vector, 50x14, 128 frames, loop from index 86, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthPoutKey1[120] = {
    // Mouth
       286,   495,   565,   506,   254,   493,
       571,   423,   408,   458,   733,   388,
       904,   354,   904,   354,   904,   354,
      1020,   427,   944,   391,  1096,   463,
      1354,   495,  1209,   498,  1500,   491,
      1790,   421,  1663,   456,  1917,   387,
      2008,   354,  2008,   354,  2008,   354,
      2259,   463,  2120,   403,  2399,   523,
      2670,   635,  2564,   593,  2776,   678,
      3015,   667,  2909,   678,  3121,   656,
      3200,   635,  3200,   635,  3200,   635,
      3200,   825,  3200,   825,  3200,   825,
      2947,   843,  3094,   836,  2800,   850,
      2446,   840,  2611,   854,  2282,   825,
      2087,   727,  2140,   792,  2034,   661,
      1918,   662,  1981,   650,  1854,   674,
      1686,   735,  1780,   709,  1591,   761,
      1328,   755,  1475,   778,  1181,   731,
      1048,   664,  1109,   699,   987,   629,
       831,   562,   936,   593,   725,   531,
};
inline const VectorKey mouthPoutKeys[] = {{0, mouthNeutralPoints}, {127, mouthPoutKey1}};
inline const VectorClip mouthPoutClip = {&mouthTopology, mouthPoutKeys, 2, 128, 86};
