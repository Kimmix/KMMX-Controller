#pragma once
// eye topology - 32x18, contours: Cheek 3, Eye 8
// Generated from Faces.vectorcraft

inline const uint8_t PROGMEM eyeContourSizes[] = {3, 8};
inline const VectorTopology eyeTopology = {eyeContourSizes, 2, 11};

inline const int16_t PROGMEM eyeNeutralPoints[66] = {
    // Cheek
       124,   576,   124,   576,   251,  1075,
       702,  1022,   702,  1022,   702,  1022,
       106,  1096,   106,  1096,   106,  1096,
    // Eye
       174,   116,   174,   116,   179,   116,
       577,   169,   343,   106,   693,   201,
       967,   331,   827,   252,  1106,   410,
      1391,   666,  1252,   518,  1391,   666,
      1093,   844,  1265,   766,   920,   921,
       514,   881,   701,   975,   402,   825,
       271,   666,   324,   748,   218,   584,
       175,   414,   190,   495,   146,   250,
};
inline const VectorKey eyeNeutralKeys[] = {{0, eyeNeutralPoints}};
inline const VectorClip eyeNeutralClip = {&eyeTopology, eyeNeutralKeys, 1, 1, 0};
