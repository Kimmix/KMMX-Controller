#pragma once
// mouthBreath - vector, 50x14, 64 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthBreathKey1[120] = {
    // Mouth
         0,   318,     0,   318,     0,   318,
       313,   140,   313,   140,   313,   140,
       364,   194,   364,   194,   364,   194,
       684,   166,   684,   166,   684,   166,
       925,   241,   925,   241,   925,   241,
      2078,    83,  2078,    83,  2078,    83,
      2308,   194,  2142,   112,  2394,   223,
      2549,   267,  2549,   267,  2549,   267,
      2824,   109,  2824,   109,  2824,   109,
      3021,   250,  3021,   250,  3021,   250,
      3204,   153,  3204,   153,  3204,   153,
      3202,   633,  3202,   633,  3202,   633,
      2911,   675,  2911,   675,  2911,   675,
      2758,   596,  2758,   596,  2758,   596,
      2425,   685,  2425,   685,  2425,   685,
      1778,   555,  2035,   513,  1769,   535,
      1556,   436,  1600,   446,  1497,   422,
       972,   532,  1263,   673,   682,   391,
       214,   486,   313,   494,   114,   478,
        79,   417,    79,   417,    79,   417,
};
inline const VectorKey mouthBreathKeys[] = {{0, mouthNeutralPoints}, {63, mouthBreathKey1}};
inline const VectorClip mouthBreathClip = {&mouthTopology, mouthBreathKeys, 2, 64, 0};
