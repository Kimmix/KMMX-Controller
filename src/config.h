#pragma once

#include <stdint.h>

// ============================================================================
// KMMX Fursuit Controller - Hardware Configuration
// ============================================================================
// This file contains the primary hardware configuration including pin
// assignments, display geometry, and user-adjustable preferences.
//
// Component-specific configurations have been moved to their respective
// module headers for better organization:
// - BLE UUIDs:              src/Network/BLE_UUIDs.h
// - Motion Detection:       src/KMMXController/MotionDetectionConfig.h
// - GooglyEye Physics:      src/Renderer/GooglyEyeConfig.h
// - Viseme/Audio:           src/Renderer/VisemeConfig.h
// ============================================================================

// ============================================================================
// SECTION 1: Board Selection & Hardware Capabilities
// ============================================================================

#if defined(BOARD_KMMX_V4)
    #include "../boards/kmmx-protogen-v4pins.h"
#else
    #error "Unknown board! Define BOARD_KMMX_V4 (V2 lives on its own branch)"
#endif

#ifndef BOARD_NAME
    #error "Board config missing BOARD_NAME"
#endif

// ============================================================================
// SECTION 2: BLE Device Names (can be overridden by platformio.ini)
// ============================================================================
// Note: BLE UUIDs have been moved to src/Network/BLE_UUIDs.h
// ============================================================================

#ifndef BLE_DEVICE_NAME
#define BLE_DEVICE_NAME "KMMX"
#endif

// ============================================================================
// SECTION 3: Display Geometry and Configuration
// ============================================================================

// --- HUB75 LED Matrix Configuration ---
const uint8_t panelResX = 64;                   // Single panel width in pixels
const uint8_t panelResY = 32;                   // Single panel height in pixels
const uint8_t panelsNumber = 2;                 // Number of panels chained together

// Calculated screen dimensions (automatically derived)
const uint8_t screenWidth = panelResX * panelsNumber;   // Total screen width = 128 pixels
const uint8_t screenHeight = panelResY;                 // Total screen height = 32 pixels

// Display settings
const uint8_t panelInitBrightness = 255;        // Initial brightness (0-255)
const uint16_t minRefreshRate = 240;            // Minimum refresh rate in Hz
const uint8_t renderFrameMs = 8;               // Render frame period in ms (8 = 125fps, 10 = 100fps, 16 = ~60fps)
const bool doubleBuffer = true;                // Enable double buffering for smoother animations
const uint8_t minimumPixelBrightness = 40;      // Minimum pixel brightness threshold for drawing

// --- Facial Feature Geometry (pixels) ---
// Offset: where the top-left of the feature's art lands on the left panel (the right panel mirrors it).
// Width x height: the size of the feature's artboard in the vector sheet (Faces.vectorcraft), so keep these in step
// with it. They set pivots and the 32x18 heart and googly eye bitmaps; nothing is clipped to them: a shape can move
// anywhere on the panel.
// Nose
const uint8_t noseWidth = 8;
const uint8_t noseHeight = 5;
const uint8_t noseOffsetX = 56;
const uint8_t noseOffsetY = 10;

// Eyes
const uint8_t eyeWidth = 32;
const uint8_t eyeHeight = 18;
const uint8_t eyeOffsetX = 15;
const uint8_t eyeOffsetY = 0;

// Mouth
const uint8_t mouthWidth = 50;
const uint8_t mouthHeight = 14;
const uint8_t mouthOffsetX = 14;
const uint8_t mouthOffsetY = 18;

// GooglyEye pupil position (depends on eyeOffsetX from above)
// Note: Physics constants are in src/Renderer/GooglyEyeConfig.h
const uint8_t googlyPupilOffsetX = eyeOffsetX + 8;

// ============================================================================
// SECTION 4: LED Configuration and User Preferences
// ============================================================================

// --- Side LED Strip (WS2812) ---
const uint8_t argbCount = 24;                   // Number of LEDs in the side strip
const uint8_t sideLEDBrightness = 128;          // LED brightness (0-255, mapped from 0-100 via BLE)
const uint32_t sideColor1RGB = 0xFF446C;        // Base color: #FF446C Reddish Pink
const uint32_t sideColor2RGB = 0xF9826C;        // Wave color: #F9826C Coral
const uint16_t sideLEDFadeInterval = 100;       // Wave update interval (ms) - slow, relaxed animation

// --- Horn LED ---
const uint8_t hornBrightness = 30;             // Horn brightness (0-100)

// --- Fan Control ---
#if HAS_FAN_CONTROL
const uint8_t fanDefaultSpeed = 0;              // Default fan speed on startup (0-100, 0 = off for safety)
#endif

// ============================================================================
// SECTION 5: Sensor and Interaction Configuration
// ============================================================================

// --- Sensor Update Rate ---
const uint8_t sensorUpdateInterval = 20;        // Sensor update interval in ms (50Hz)

// --- Proximity/Boop Detection ---
const uint16_t boopMinThreshold = 100;          // Minimum proximity distance to activate boop
const uint16_t boopMaxThreshold = 900;          // Maximum proximity detection range
const uint16_t boopMaxDuration = 2000;          // Maximum duration for calculating boop speed (ms)
const uint16_t boopHeartDuration = 5000;        // Heart FX duration (ms)
const uint16_t boopFaceDuration = 3000;         // Post-release eye and mouth loop duration (ms)
const uint8_t boopLoopDurationPercent = 70;     // Percentage of boop loop duration relative to full animation

// ============================================================================
// COMPONENT-SPECIFIC CONFIGURATIONS
// ============================================================================
// The following configurations have been moved to their respective module
// headers for better organization and maintainability:
//
// - Motion Detection (Tilt, Petting, Tap, Idle, Upside-Down):
//   → src/KMMXController/MotionDetectionConfig.h
//
// - GooglyEye Physics (acceleration, drag, elasticity):
//   → src/Renderer/GooglyEyeConfig.h
//
// - Viseme/Audio Processing (FFT, frequency ranges, I2S settings):
//   → src/Renderer/VisemeConfig.h
//
// - BLE Service and Characteristic UUIDs:
//   → src/Network/BLE_UUIDs.h
//
// Include the appropriate header files in your module implementations.
// ============================================================================
