#pragma once
// mouthAngry - vector, 50x14, 128 frames, loop from index 86, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthAngryKey1[120] = {
    // Mouth
      2175,   666,  2159,   709,  2191,   623,
      2229,   557,  2213,   582,  2251,   523,
      2309,   457,  2278,   488,  2340,   426,
      2412,   384,  2375,   400,  2457,   366,
      2555,   327,  2505,   346,  2606,   308,
      2711,   274,  2658,   290,  2764,   258,
      2869,   234,  2817,   244,  2922,   223,
      3022,   215,  2973,   217,  3040,   214,
      3102,   217,  3073,   213,  3131,   222,
      3160,   258,  3157,   233,  3166,   294,
      3124,   401,  3150,   346,  3097,   455,
      3022,   565,  3060,   514,  2985,   615,
      2921,   683,  2948,   659,  2901,   701,
      2867,   722,  2885,   713,  2850,   732,
      2806,   748,  2831,   739,  2771,   760,
      2678,   791,  2727,   775,  2629,   806,
      2522,   835,  2576,   822,  2468,   849,
      2365,   866,  2414,   860,  2315,   872,
      2235,   867,  2271,   873,  2185,   858,
      2155,   792,  2162,   830,  2149,   755,
};
inline const VectorKey mouthAngryKeys[] = {{0, mouthNeutralPoints}, {127, mouthAngryKey1}};
inline const VectorClip mouthAngryClip = {&mouthTopology, mouthAngryKeys, 2, 128, 86};
