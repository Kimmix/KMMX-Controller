#pragma once

#include <Adafruit_Sensor.h>
#include "Devices/LEDMatrixDisplay/Hub75DMA.h"
#include "Bitmaps/Bitmaps.h"
#include "Vectors/Vectors.h"
#include "Utils/Utils.h"
#include "Renderer/GooglyEye.h"
#include "Renderer/ClipPlayer.h"
#include "Renderer/FaceMotion.h"
#include "Renderer/IdleRhythm.h"
#include "Types/SensorData.h"

enum class EyeStateEnum { IDLE,
                          BLINK,
                          BOOP,
                          ARROW,
                          GOOGLY,
                          OEYE,
                          HEART,
                          SMILE,
                          ANGRY,
                          SLEEP,
                          SAD,
                          CRY,
                          DOUBTED,
                          ROUNDED,
                          SHARP,
                          GIGGLE,
                          UNIMPRESSED };

/**
 * Eye expressions. One ClipPlayer draws everything; expressions that play a clip are listed in a
 * table in EyeState.cpp (clip, motion, auto-reset). Changing state crossfades from the current shape into the
 * new one; only the bitmap faces (heart, googly) wait for the eye to play back to neutral first. FaceMotion adds
 * gaze, glances, breathing and squash on top of every clip pose. While idle the eyes play what IdleRhythm conducts:
 * its looks, blinks, winks and sighs, and they breathe with its breath.
 */
class EyeState {
   public:
    EyeState(Hub75DMA* display, const IdleRhythm* rhythm);
    void update();
    void setState(EyeStateEnum newState, bool isPersistent = false, unsigned long durationMs = 0);
    void savePrevState(EyeStateEnum newState);
    void playPrevState();
    EyeStateEnum getState() const;
    void setSensorData(const SensorData& data);
    void setBoopCompleted(bool completed);
    void releaseBoop(unsigned long durationMs);
    // A jelly wobble of the eyes (on a boop, with the heart).
    void wobble(const WobbleStyle& style);
    // How close a boop hand is, smoothed: 0 = none, 1 = at the closest boop distance (or touching).
    float boopCloseness() const { return motion.closeness(); }
    // Pixels the eyes lag behind a head nod (+ = down), for the mouth and nose to follow in part.
    float headNod() const { return motion.nod(); }

   private:
    Hub75DMA* display;
    const IdleRhythm* rhythm;
    ClipPlayer player{eyeNeutralClip};
    FaceMotion motion{14, eyeHeight};  // pivot: the middle of the eye's bottom edge
    SensorData sensorData;
    GooglyEye googlyEye;
    EyeStateEnum prevState = EyeStateEnum::IDLE, currentState = EyeStateEnum::IDLE;
    bool boopCompleted = false;

    // Switch to a bitmap face waiting for the player to return to neutral
    bool isReturning = false;
    EyeStateEnum pendingState = EyeStateEnum::IDLE;
    bool pendingPersistent = false;
    unsigned long pendingDuration = 0;

    unsigned long stateStartTime = 0;       // When current state started (for auto-reset)
    unsigned long customResetDuration = 0;  // Custom duration override (0 = use the expression's auto-reset)

    // Following the conductor: the last look, look shape and blink cue taken up
    uint16_t seenLook = 0, shapeLook = 0, seenBlink = 0;
    bool reapplyLook = false;  // after a blink: reopen into the current look
    bool glancing = false;     // the gaze is off centre for a look

    uint16_t blinkMs = 150;      // whole blink, close + open
    bool blinkClosing = false;
    bool shouldDoubleBlink = false;
    uint8_t blinkCount = 0;
    unsigned long blinkResumeAt = 0;  // non-zero while paused between double-blink halves

    // Wink: one eye closes while idle (instead of a blink); 0 = not winking
    unsigned long winkStart = 0;
    bool winkRight = false;

    // Sleep: eyes close over fullSleepCloseMs
    unsigned long startSleepTime;
    unsigned long nextSleepStep = 0;

    void applyState(EyeStateEnum newState, bool isPersistent, unsigned long durationMs);
    void draw(FacePose pose);
    void drawWink(const FacePose& open);
    void idleFace();
    void followGaze(bool free);
    void beginBlink();
    void startBlink();
    void blink();
    void sleepFace();
    void resetSleepFace();
    void renderGooglyEye();
};
