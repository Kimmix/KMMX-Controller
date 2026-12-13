#pragma once
// mouthWorry - vector, 50x14, 128 frames, loop from index 86, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthWorryKey1[120] = {
    // Mouth
       881,   539,   953,   533,   872,   517,
      1031,   371,   946,   441,  1115,   301,
      1247,   240,  1211,   237,  1267,   242,
      1379,   357,  1359,   336,  1379,   357,
      1619,   240,  1619,   240,  1683,   313,
      1857,   450,  1774,   402,  1944,   500,
      2129,   412,  2037,   462,  2222,   363,
      2400,   302,  2314,   301,  2478,   304,
      2742,   569,  2632,   533,  2772,   579,
      2963,   539,  2866,   562,  3060,   517,
      3200,   478,  3159,   489,  3200,   478,
      3200,   813,  3200,   813,  3120,   824,
      2925,   843,  3023,   836,  2828,   851,
      2651,   843,  2731,   853,  2485,   823,
      2372,   654,  2483,   700,  2319,   632,
      2080,   703,  2201,   663,  1960,   743,
      1771,   808,  1836,   793,  1687,   828,
      1573,   748,  1629,   795,  1517,   701,
      1391,   605,  1464,   640,  1325,   572,
      1141,   543,  1234,   553,  1048,   533,
};
inline const VectorKey mouthWorryKeys[] = {{0, mouthNeutralPoints}, {127, mouthWorryKey1}};
inline const VectorClip mouthWorryClip = {&mouthTopology, mouthWorryKeys, 2, 128, 86};
