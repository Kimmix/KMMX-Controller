#pragma once
// mouthWorry - vector, 50x14, 128 frames, loop from index 86, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthWorryKey1[120] = {
    // Mouth
      1170,   593,  1234,   588,  1163,   575,
      1302,   454,  1228,   512,  1376,   396,
      1491,   346,  1459,   343,  1508,   348,
      1606,   442,  1589,   425,  1606,   442,
      1817,   346,  1817,   346,  1872,   406,
      2025,   519,  1952,   479,  2101,   561,
      2263,   488,  2182,   529,  2344,   447,
      2499,   397,  2425,   396,  2568,   398,
      2799,   618,  2703,   588,  2825,   626,
      2993,   593,  2908,   612,  3077,   575,
      3200,   542,  3164,   552,  3200,   542,
      3200,   819,  3200,   819,  3130,   828,
      2960,   845,  3045,   838,  2875,   851,
      2720,   844,  2789,   853,  2574,   827,
      2475,   688,  2572,   726,  2429,   669,
      2220,   728,  2326,   695,  2115,   762,
      1949,   815,  2006,   803,  1876,   831,
      1776,   765,  1825,   804,  1727,   727,
      1617,   647,  1680,   677,  1559,   620,
      1398,   596,  1479,   604,  1317,   588,
};
inline const VectorKey mouthWorryKeys[] = {{0, mouthNeutralPoints}, {127, mouthWorryKey1}};
inline const VectorClip mouthWorryClip = {&mouthTopology, mouthWorryKeys, 2, 128, 86};
