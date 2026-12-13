#pragma once
// mouth topology - 50x14, contours: Mouth 20
// Generated from Faces.vectorcraft

inline const uint8_t PROGMEM mouthContourSizes[] = {20};
inline const VectorTopology mouthTopology = {mouthContourSizes, 1, 20};

inline const int16_t PROGMEM mouthNeutralPoints[120] = {
    // Mouth
       100,   316,   100,   316,   100,   316,
       305,   311,   305,   311,   305,   311,
       340,   384,   340,   384,   340,   384,
       676,   336,   676,   336,   676,   336,
       911,   479,   911,   479,   911,   479,
      2074,   373,  2074,   373,  2074,   373,
      2423,   587,  2256,   505,  2590,   670,
      2590,   670,  2590,   670,  2590,   670,
      2820,   399,  2820,   399,  2820,   399,
      3006,   655,  3006,   655,  3006,   655,
      3200,   443,  3200,   443,  3200,   443,
      3200,   750,  3200,   750,  3200,   750,
      3039,   791,  3039,   791,  3039,   791,
      2905,   711,  2905,   711,  2905,   711,
      2554,   862,  2554,   862,  2554,   862,
      1907,   699,  2163,   657,  1898,   680,
      1722,   532,  1766,   542,  1663,   518,
      1101,   676,  1391,   817,   811,   535,
       335,   442,   435,   449,   236,   434,
       118,   354,   118,   354,   118,   354,
};
inline const VectorKey mouthNeutralKeys[] = {{0, mouthNeutralPoints}};
inline const VectorClip mouthNeutralClip = {&mouthTopology, mouthNeutralKeys, 1, 1, 0};
