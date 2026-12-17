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
       175,   405,   175,   405,   340,   437,
       648,   492,   501,   467,   795,   518,
      1042,   557,   929,   540,  1269,   593,
      1412,   612,  1412,   612,  1412,   612,
      1405,   617,  1405,   617,  1394,   627,
      1259,   641,  1358,   641,  1159,   641,
       732,   580,   996,   627,   464,   533,
       253,   457,   325,   489,   180,   425,
};
inline const VectorKey eyeSleepKeys[] = {{0, eyeNeutralPoints}, {95, eyeSleepKey1}};
inline const VectorClip eyeSleepClip = {&eyeTopology, eyeSleepKeys, 2, 96, 0};
