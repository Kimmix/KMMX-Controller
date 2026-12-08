#pragma once
#include "esp_dsp.h"
#include "Utils/Utils.h"
#include "VisemeConfig.h"
#include "VisemeCore.h"
#include "AudioWindow.h"
#include "Devices/Microphone/I2SMicrophone.h"
#include "Vectors/Vectors.h"
#include <freertos/semphr.h>

class Viseme {
public:
    enum VisemeType { AH, EE, OH, OO, TH };
    static constexpr uint8_t openingSteps = 60;  // status.opening runs 0 (closed) .. openingSteps (fully open)

    // Mouth shape and how open it is, from the latest audio frame.
    struct Pose { uint8_t shape = AH; uint8_t opening = 0; };

    bool initMic();
    void taskFailed();
    Pose renderViseme(bool talking);
    // Use this rather than mouthAHClip etc. directly: clip headers are per-file (static), so the key poses
    // would be compiled into every .cpp that names them.
    static const Clip& clip(uint8_t shape);
    struct Snapshot { LipSync::Settings settings; LipSync::Status status; };
    Snapshot snapshot();
    std::array<uint8_t, LipSync::ScalesSize> readScales();
    void writeScales(const uint8_t* bytes, size_t size);
    void readSettings(uint8_t* bytes);
    void readStatus(uint8_t* bytes);
    void writeSettings(const uint8_t* bytes, size_t size);
private:
    I2SMicrophone mic;
    StaticSemaphore_t mutexStorage;
    SemaphoreHandle_t mutex = xSemaphoreCreateMutexStatic(&mutexStorage);
    LipSync::Core core;
    int32_t i2sBuffer[i2sHopSamples];
    LipSync::AudioWindow audioWindow;
    // The ESP32-S3 FFT uses paired loads/stores; keep alignment independent of sensor layout.
    alignas(16) float fftBuffer[2 * i2sSamples];
    float hannWindow[i2sSamples];

};
