#pragma once
// eyeBlink - vector, 32x18, 32 frames, loopStart 0, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeBlinkKey1[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       162,   277,   162,   277,   167,   277,
       460,   339,   261,   283,   559,   367,
       840,   466,   685,   407,   917,   495,
      1093,   567,  1002,   528,  1185,   606,
      1391,   700,  1284,   650,  1391,   700,
      1164,   656,  1296,   685,  1032,   627,
       717,   526,   864,   584,   483,   434,
       264,   333,   344,   372,   184,   293,
};
inline const VectorKey eyeBlinkKeys[] = {{0, eyeNeutralPoints}, {31, eyeBlinkKey1}};
inline const VectorClip eyeBlinkClip = {&eyeTopology, eyeBlinkKeys, 2, 32, 0};
