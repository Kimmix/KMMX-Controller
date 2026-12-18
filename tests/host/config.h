#pragma once
#include <cstdint>
#define HAS_FAN_CONTROL 1
#define FAN_PWM_PIN 40
const uint16_t boopMinThreshold = 100;
const uint16_t boopMaxThreshold = 900;
const uint16_t boopMaxDuration = 2000;
const uint8_t renderFrameMs = 8;
