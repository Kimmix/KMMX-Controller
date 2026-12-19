#include "KMMXController.h"
#include "Network/BLE.h"
#include "Utils/Utils.h"  // Use optimized utility functions
#include "MotionDetectionConfig.h"  // For tap magnitude constants

extern BLEManager* bleManager;

// OLED Layout Constants
namespace OLEDLayout {
    // Update settings
    constexpr unsigned long UPDATE_INTERVAL = 100;  // 10Hz; keeps shared I2C bus responsive

    // Face mirror positions (top half)
    constexpr int FACE_EYE_X = 0;
    constexpr int FACE_EYE_Y = 0;
    constexpr int FACE_NOSE_X = 50;
    constexpr int FACE_NOSE_Y = 10;
    constexpr int FACE_MOUTH_X = 7;
    constexpr int FACE_MOUTH_Y = 18;

    // Accelerometer (bottom left, 28 pixel height)
    constexpr int ACCEL_CENTER_X = 19;
    constexpr int ACCEL_CENTER_Y = 50;
    constexpr int ACCEL_RANGE = 13;
    constexpr int ACCEL_MIN_X = 8;
    constexpr int ACCEL_MAX_X = 29;
    constexpr int ACCEL_MIN_Y = 39;
    constexpr int ACCEL_MAX_Y = 60;
    constexpr int ZBAR_X = 0;
    constexpr int ZBAR_WIDTH = 6;

    // Sensor bars positions (bottom right)
    constexpr int BAR_LABEL_X = 38;
    constexpr int BAR_START_X = 48;
    constexpr int BAR_WIDTH = 75;  // Ends at x=122, aligned with proximity bar
    constexpr int PROX_BAR_WIDTH = 30;  // Equal width for both bars
    constexpr int TAP_BAR_WIDTH = 30;   // Equal width for both bars
    constexpr int BAR_HEIGHT = 6;
    // Tap bar on the left
    constexpr int TAP_LABEL_X = 38;     // Tap label X position (left-most)
    constexpr int TAP_BAR_X = 48;       // Tap bar X position (10px after label for proper spacing)
    constexpr int TAP_BAR_Y = 37;
    constexpr int TAP_LABEL_Y = 43;
    // Proximity bar on the right (after tap bar)
    constexpr int PROX_LABEL_X = 83;    // Proximity label X position (5px gap after tap bar ends at 78)
    constexpr int PROX_BAR_X = 93;      // Proximity bar X position (10px after "P:" label)
    constexpr int PROX_BAR_Y = 37;      // Same Y as tap bar
    constexpr int PROX_LABEL_Y = 43;    // Same Y as tap label
    constexpr int VU_BAR_Y = 46;
    constexpr int VU_LABEL_Y = 52;
    constexpr int VISEME_Y = 60;

    // Bluetooth icon (top right)
    constexpr int BT_X = 118;
    constexpr int BT_Y = 2;
    constexpr int BT_SIZE = 10;

    // State names (top half)
    constexpr int STATE_LABEL_X = 68;
    constexpr int STATE_VALUE_X = 80;
    constexpr int EYE_STATE_Y = 8;
    constexpr int MOUTH_STATE_Y = 18;

    // FPS counter (top right, below states)
    constexpr int FPS_X = 68;
    constexpr int FPS_Y = 28;

    // Sensor value ranges
    constexpr int SENSOR_MIN = 0;
    constexpr int SENSOR_MAX = 1023;
    constexpr float GRAVITY = 9.8f;
}

// State name lookup tables
namespace StateNames {
    const char* getEyeStateName(EyeStateEnum state) {
        switch (state) {
            case EyeStateEnum::IDLE:    return "IDLE";
            case EyeStateEnum::BLINK:   return "BLINK";
            case EyeStateEnum::BOOP:    return "BOOP";
            case EyeStateEnum::ARROW:   return "ARROW";
            case EyeStateEnum::GOOGLY:  return "GOOGLY";
            case EyeStateEnum::OEYE:    return "OEYE";
            case EyeStateEnum::HEART:   return "HEART";
            case EyeStateEnum::SMILE:   return "SMILE";
            case EyeStateEnum::ANGRY:   return "ANGRY";
            case EyeStateEnum::SLEEP:   return "SLEEP";
            case EyeStateEnum::SAD:     return "SAD";
            case EyeStateEnum::CRY:     return "CRY";
            case EyeStateEnum::DOUBTED: return "DOUBT";
            case EyeStateEnum::ROUNDED: return "ROUND";
            case EyeStateEnum::SHARP:   return "SHARP";
            default:                    return "?";
        }
    }

    const char* getMouthStateName(MouthStateEnum state) {
        switch (state) {
            case MouthStateEnum::IDLE:      return "IDLE";
            case MouthStateEnum::BOOP:      return "BOOP";
            case MouthStateEnum::ANGRYBOOP: return "ANGRY";
            case MouthStateEnum::TALKING:   return "TALK";
            case MouthStateEnum::WAH:       return "WAH";
            case MouthStateEnum::EH:        return "EH";
            case MouthStateEnum::POUT:      return "POUT";
            case MouthStateEnum::DROOLING:  return "DROOL";
            case MouthStateEnum::ANGRY:     return "ANGRY";
            case MouthStateEnum::LOWER:     return "LOWER";
            case MouthStateEnum::SHOCK:     return "SHOCK";
            case MouthStateEnum::SMALL:     return "SMALL";
            case MouthStateEnum::WORRY:     return "WORRY";
            default:                        return "?";
        }
    }

    const char* getVisemeName(Viseme::VisemeType viseme) {
        switch (viseme) {
            case Viseme::AH: return "AH";
            case Viseme::EE: return "EE";
            case Viseme::OH: return "OH";
            case Viseme::OO: return "OO";
            case Viseme::TH: return "TH";
            default:         return "n/a";
        }
    }
}

// Helper function to draw a horizontal bar
namespace {
    void drawHorizontalBar(SSD1306& display, int x, int y, int width, int height, int level) {
        display.drawFrame(x, y, width, height);
        // Only draw fill if level is large enough to avoid negative/zero width artifacts
        // Need at least 3 pixels (1px border + 1px fill + 1px border)
        if (level >= 3) {
            int fillWidth = level - 2;
            int fillHeight = height - 2;
            // Extra safety check to prevent display artifacts
            if (fillWidth > 0 && fillHeight > 0) {
                display.drawBox(x + 1, y + 1, fillWidth, fillHeight);
            }
        }
    }
}

void KMMXController::updateOLED() {
    static unsigned long lastOLEDUpdate = 0;

    unsigned long currentTime = millis();
    if (currentTime - lastOLEDUpdate < OLEDLayout::UPDATE_INTERVAL) {
        return;
    }
    lastOLEDUpdate = currentTime;

    oledDisplay.clear();
    oledDisplay.setFont(u8g2_font_5x8_tr);

    if (slotMachine.isEnabled()) {
        drawOLEDSlotMachine();
        oledDisplay.update();
        return;
    }

    const SensorData& sensors = getSensorData();

    // Draw all HUD components
    drawOLEDFaceMirror();
    drawOLEDBluetooth();
    drawOLEDStateNames();
    drawOLEDFPS();
    drawOLEDSensorBars(sensors);
    drawOLEDAccelerometer(sensors);

    oledDisplay.update();
}

void KMMXController::drawOLEDSlotMachine() {
    auto* u8g2 = oledDisplay.getU8g2();
    const SlotMachine::State state = slotMachine.getState();
    const SlotMachine::Outcome outcome = slotMachine.getOutcome();

    oledDisplay.drawFrame(0, 0, 128, 64);
    oledDisplay.drawText(34, 10, "SLOT MACHINE");
    u8g2->drawLine(1, 13, 126, 13);

    if (state == SlotMachine::State::READY) {
        const uint8_t charge = slotMachine.getCharge();
        oledDisplay.drawText(charge ? 43 : 31, 29, charge ? "CHARGING" : "BOOP TO SPIN");
        drawHorizontalBar(oledDisplay, 12, 38, 104, 12, charge * 104 / 100);
        char percent[8];
        snprintf(percent, sizeof(percent), "%u%%", charge);
        oledDisplay.drawText(56, 60, percent);
        return;
    }

    if (state == SlotMachine::State::SPINNING) {
        oledDisplay.drawText(slotMachine.isAnticipating() ? 37 : 43, 27,
                             slotMachine.isAnticipating() ? "SO CLOSE..." : "SPINNING");
        const uint8_t stopped = slotMachine.getStoppedReels();
        const uint8_t matching = slotMachine.getMatchingReels();
        for (uint8_t i = 0; i < 3; ++i) {
            const int x = 19 + i * 34;
            oledDisplay.drawFrame(x, 34, 22, 22);
            if (matching & (1 << i)) {
                oledDisplay.drawBox(x + 4, 38, 14, 14);
            } else if (i >= stopped) {
                const int y = 37 + (millis() / 100 + i * 4) % 16;
                u8g2->drawLine(x + 3, y, x + 18, y);
            }
        }
        return;
    }

    if (state == SlotMachine::State::REVEAL) {
        oledDisplay.setFont(u8g2_font_6x12_tr);
        oledDisplay.drawText(13, 41, "AND THE RESULT IS...");
        return;
    }

    oledDisplay.setFont(u8g2_font_6x12_tr);
    if (outcome == SlotMachine::Outcome::WIN) {
        const uint8_t symbol = slotMachine.getResultSymbol();
        const char* names[] = {"RAM", "HEARTS", "STARS", "DIAMONDS"};
        oledDisplay.drawText(symbol == 3 ? 23 : 32, 34, symbol == 3 ? "MEGA JACKPOT!" : "JACKPOT!");
        const char* name = names[symbol % 4];
        oledDisplay.drawText((128 - u8g2->getStrWidth(name)) / 2, 53, name);
    } else {
        oledDisplay.drawText(31, 40, "AW DANG IT");
    }
}

void KMMXController::drawOLEDFaceMirror() {
    using namespace OLEDLayout;

    // Each feature as last drawn on the panel, moved by the same amount from its panel spot to its OLED spot.
    // Copies: the render task (other core) replaces them as it draws.
    const DrawnFeature eye = display.getLastEye();
    const DrawnFeature nose = display.getLastNose();
    const DrawnFeature mouth = display.getLastMouth();
    const auto draw = [&](const DrawnFeature& f, int x, int y) {
        if (f.bitmap) oledDisplay.drawBitmap(f.box.x + x, f.box.y + y, f.bitmap, f.box.width, f.box.height);
    };
    draw(eye, FACE_EYE_X - eyeOffsetX, FACE_EYE_Y - eyeOffsetY);
    draw(nose, FACE_NOSE_X - noseOffsetX, FACE_NOSE_Y - noseOffsetY);
    draw(mouth, FACE_MOUTH_X - mouthOffsetX, FACE_MOUTH_Y - mouthOffsetY);
}

void KMMXController::drawOLEDBluetooth() {
    if (!bleManager->isConnected()) {
        return;
    }

    using namespace OLEDLayout;
    auto* u8g2 = oledDisplay.getU8g2();

    // Central vertical line (spine)
    u8g2->drawLine(BT_X, BT_Y, BT_X, BT_Y + BT_SIZE);

    // Top-right diagonal
    u8g2->drawLine(BT_X, BT_Y, BT_X + 4, BT_Y + 3);

    // Middle-right to top diagonal
    u8g2->drawLine(BT_X + 4, BT_Y + 3, BT_X, BT_Y + 5);

    // Middle-right to bottom diagonal
    u8g2->drawLine(BT_X, BT_Y + 5, BT_X + 4, BT_Y + 7);

    // Bottom-right diagonal
    u8g2->drawLine(BT_X + 4, BT_Y + 7, BT_X, BT_Y + BT_SIZE);

    // Left side cross-diagonals
    u8g2->drawLine(BT_X - 4, BT_Y + 3, BT_X, BT_Y + 5);
    u8g2->drawLine(BT_X, BT_Y + 5, BT_X - 4, BT_Y + 7);
}

void KMMXController::drawOLEDStateNames() {
    using namespace OLEDLayout;

    const char* eyeStateName = StateNames::getEyeStateName(eyeState.getState());
    const char* mouthStateName = StateNames::getMouthStateName(mouthState.getState());

    oledDisplay.drawText(STATE_LABEL_X, EYE_STATE_Y, "E:");
    oledDisplay.drawText(STATE_VALUE_X, EYE_STATE_Y, eyeStateName);
    oledDisplay.drawText(STATE_LABEL_X, MOUTH_STATE_Y, "M:");
    oledDisplay.drawText(STATE_VALUE_X, MOUTH_STATE_Y, mouthStateName);
}

void KMMXController::drawOLEDFPS() {
    using namespace OLEDLayout;

    float currentFPS = getFPS();

    // Format: "FPS:240"
    char fpsText[16];
    snprintf(fpsText, sizeof(fpsText), "FPS:%d", (int)currentFPS);
    oledDisplay.drawText(FPS_X, FPS_Y, fpsText);
}

void KMMXController::drawOLEDSensorBars(const SensorData& sensors) {
    using namespace OLEDLayout;

    // Tap magnitude bar (always visible, equal width, on the LEFT)
    oledDisplay.drawText(TAP_LABEL_X, TAP_LABEL_Y, "T:");

    // Calculate decaying tap magnitude with exponential curve
    int tapLevel = 0;
    if (tapDetector.lastTapMagnitude > 0) {
        constexpr unsigned long DECAY_DURATION = 1000;  // Decay duration in milliseconds
        constexpr int MIN_PIXELS_TO_RENDER = 3;         // Minimum pixels needed for visible fill

        unsigned long timeSinceTap = millis() - tapDetector.lastTapDisplayTime;

        // Apply exponential decay: magnitude × (1 - t/duration)²
        float currentMagnitude = tapDetector.lastTapMagnitude;
        if (timeSinceTap < DECAY_DURATION) {
            float t = float(timeSinceTap) / float(DECAY_DURATION);
            currentMagnitude *= (1.0f - t) * (1.0f - t);
        } else {
            currentMagnitude = 0.0f;
        }

        if (currentMagnitude >= tapMagnitudeMin) {
            float clampedMagnitude = constrain(currentMagnitude, tapMagnitudeMin, tapMagnitudeMax);
            float normalized = (clampedMagnitude - tapMagnitudeMin) / (tapMagnitudeMax - tapMagnitudeMin);
            float scaled = sqrtf(normalized);

            // Map to bar width
            tapLevel = (int)(scaled * TAP_BAR_WIDTH);
            tapLevel = constrain(tapLevel, 0, TAP_BAR_WIDTH);

            // Prevent flash artifacts by skipping very small values
            if (tapLevel < MIN_PIXELS_TO_RENDER) {
                tapLevel = 0;
            }
        }
    }
    drawHorizontalBar(oledDisplay, TAP_BAR_X, TAP_BAR_Y, TAP_BAR_WIDTH, BAR_HEIGHT, tapLevel);

    // Proximity bar (equal width, on the RIGHT)
    const auto tof = Visor::snapshot();
    if (tof.status) {
        char label[12];
        if (tof.status == 1) snprintf(label, sizeof(label), "%u/%u", tof.raw, tof.proximity);
        else if (tof.status == 2) snprintf(label, sizeof(label), "ERR %u", tof.error);
        else snprintf(label, sizeof(label), "STALE");
        oledDisplay.drawText(PROX_LABEL_X, PROX_LABEL_Y, label);
    } else if (boopInitialized) {
        oledDisplay.drawText(PROX_LABEL_X, PROX_LABEL_Y, "P:");
        // Proximity sensor initialized - show bar
        int proxLevel = fastMap<int>(sensors.proximity, SENSOR_MIN, SENSOR_MAX, 0, PROX_BAR_WIDTH);
        drawHorizontalBar(oledDisplay, PROX_BAR_X, PROX_BAR_Y, PROX_BAR_WIDTH, BAR_HEIGHT, proxLevel);
    } else {
        // Proximity sensor not initialized - show "n/a"
        oledDisplay.drawText(PROX_BAR_X, PROX_LABEL_Y, "n/a");
    }

    // VU meter bar (uses loudness from viseme/microphone)
    oledDisplay.drawText(BAR_LABEL_X, VU_LABEL_Y, "VU");
    const auto audio = mouthState.viseme.snapshot();
    const float envelope = audio.status.rms;
    const float gateThreshold = audio.settings.threshold;
    const float meterMax = max(100.0f, gateThreshold * 1.25f);
    int vuLevel = constrain(int(envelope / meterMax * BAR_WIDTH), 0, BAR_WIDTH);
    drawHorizontalBar(oledDisplay, BAR_START_X, VU_BAR_Y, BAR_WIDTH, BAR_HEIGHT, vuLevel);
    auto* u8g2 = oledDisplay.getU8g2();
    const int gatePos = BAR_START_X + constrain(int(gateThreshold / meterMax * BAR_WIDTH), 0, BAR_WIDTH - 1);
    u8g2->drawLine(gatePos, VU_BAR_Y, gatePos, VU_BAR_Y + BAR_HEIGHT - 1);
    char label[32];
    if (audio.status.mic != LipSync::MicState::Ready) snprintf(label, sizeof(label), "MIC ERROR");
    else if (audio.status.result != LipSync::Result::Ok) snprintf(label, sizeof(label), "Audio error %u", unsigned(audio.status.result));
    else snprintf(label, sizeof(label), "%s %s %u T:%.0f",
        StateNames::getVisemeName(Viseme::VisemeType(audio.status.shape)),
        audio.status.gate ? "ON" : "OFF", audio.status.opening, gateThreshold);
    oledDisplay.drawText(BAR_LABEL_X, VISEME_Y, label);
}

void KMMXController::drawOLEDAccelerometer(const SensorData& sensors) {
    using namespace OLEDLayout;
    auto* u8g2 = oledDisplay.getU8g2();

    // Map fused pitch/roll (±90° = box edge) to screen; same axes as the old accelX/accelZ mapping
    int crosshairX = ACCEL_CENTER_X + (int)(sensors.pitch * ACCEL_RANGE / 90.0f);
    int crosshairY = ACCEL_CENTER_Y - (int)(sensors.roll * ACCEL_RANGE / 90.0f);

    // Clamp to screen bounds (optimized fastClamp)
    crosshairX = fastClamp<int>(crosshairX, ACCEL_MIN_X, ACCEL_MAX_X);
    crosshairY = fastClamp<int>(crosshairY, ACCEL_MIN_Y, ACCEL_MAX_Y);

    // Draw crosshair box
    int boxSize = (ACCEL_RANGE + 1) * 2;
    oledDisplay.drawFrame(ACCEL_CENTER_X - ACCEL_RANGE - 1,
                          ACCEL_CENTER_Y - ACCEL_RANGE - 1,
                          boxSize, boxSize);

    // Draw crosshair lines
    u8g2->drawLine(crosshairX - 3, crosshairY, crosshairX + 3, crosshairY);
    u8g2->drawLine(crosshairX, crosshairY - 3, crosshairX, crosshairY + 3);

    // Z-axis vertical bar
    int zBarHeight = boxSize;
    int zBarY = ACCEL_CENTER_Y - ACCEL_RANGE - 1;
    int zBarCenter = zBarHeight / 2;
    int zBarPos = zBarCenter - (int)(sensors.accelZ * zBarCenter / GRAVITY);
    zBarPos = constrain(zBarPos, 0, zBarHeight - 3);

    // Draw Z-bar
    oledDisplay.drawFrame(ZBAR_X, zBarY, ZBAR_WIDTH, zBarHeight);
    u8g2->drawLine(ZBAR_X, zBarY + zBarCenter, ZBAR_X + ZBAR_WIDTH - 1, zBarY + zBarCenter);
    oledDisplay.drawBox(ZBAR_X + 1, zBarY + zBarPos, ZBAR_WIDTH - 2, 3);
}
