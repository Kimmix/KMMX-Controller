#pragma once
// mouthBreath - vector, 50x14, 64 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "mouthTopology.h"

inline const int16_t PROGMEM mouthBreathKey1[120] = {
    // Mouth
        94,   314,    94,   314,    94,   314,
       299,   311,   299,   311,   299,   311,
       334,   359,   334,   359,   334,   359,
       670,   254,   670,   254,   670,   254,
       905,   348,   905,   348,   905,   348,
      2068,   278,  2068,   278,  2068,   278,
      2417,   419,  2250,   365,  2584,   472,
      2584,   472,  2584,   472,  2584,   472,
      2814,   295,  2814,   295,  2814,   295,
      3000,   463,  3000,   463,  3000,   463,
      3194,   324,  3194,   324,  3194,   324,
      3194,   525,  3194,   525,  3194,   525,
      3032,   552,  3032,   552,  3032,   552,
      2899,   500,  2899,   500,  2899,   500,
      2548,   599,  2548,   599,  2548,   599,
      1901,   492,  2157,   464,  1892,   479,
      1716,   382,  1760,   389,  1657,   373,
      1095,   477,  1385,   569,   804,   384,
       329,   396,   429,   401,   230,   391,
       112,   339,   112,   339,   112,   339,
};
inline const VectorKey mouthBreathKeys[] = {{0, mouthNeutralPoints}, {63, mouthBreathKey1}};
inline const VectorClip mouthBreathClip = {&mouthTopology, mouthBreathKeys, 2, 64, 0};
