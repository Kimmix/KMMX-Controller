#pragma once
#include <atomic>
#include <Adafruit_Sensor.h>
#include "Devices/LEDMatrixDisplay/Hub75DMA.h"
#include "Vectors/Vectors.h"
#include "Utils/Utils.h"
#include "Renderer/Viseme.h"
#include "Renderer/ClipPlayer.h"
#include "Renderer/FaceMotion.h"
#include "Types/SensorData.h"

enum class MouthStateEnum { IDLE,
                            BOOP,
                            ANGRYBOOP,
                            TALKING,
                            WAH,
                            EH,
                            POUT,
                            DROOLING,
                            ANGRY,
                            LOWER,
                            SHOCK,
                            SMALL,
                            WORRY };

/**
 * Mouth expressions. One ClipPlayer draws everything; expressions that play a clip are listed in a
 * table in MouthState.cpp (clip, motion). Idle breathing, boop, angry-boop and lip sync drive the
 * player's pose directly. Changing state crossfades from the current shape into the new one.
 */
class MouthState {
   public:
    MouthState(Hub75DMA* display);
    Viseme viseme;
    void startMic();
    void update();
    void setState(MouthStateEnum newState, bool isPersistent = false, unsigned long durationMs = 0);
    void savePrevState(MouthStateEnum newState);
    void playPrevState();
    MouthStateEnum getState() const;
    void setSensorData(const SensorData& data);
    void setBoopCompleted(bool completed);
    void releaseBoop(unsigned long durationMs);
    // A jelly wobble with the eyes' (on a boop, with the heart): smaller and a beat later.
    void wobble(const WobbleStyle& style);
    void setSlowAnimation(bool slow);
    // Pixels the mouth lags behind a head nod (+ = down): a share of the eyes' (FaceMotion::nod).
    void setNod(float px) { nod = px; }

   private:
    Hub75DMA* display;
    ClipPlayer player{mouthNeutralClip};
    Jelly jelly;
    float nod = 0;
    SensorData sensorData;
    bool boopCompleted = false;
    MouthStateEnum prevState = MouthStateEnum::IDLE;
    std::atomic<MouthStateEnum> currentState{MouthStateEnum::IDLE};
    unsigned long stateStartTime = 0;       // When current state started (for auto-reset)
    unsigned long customResetDuration = 0;  // Custom duration override (0 = infinite)

    // Lip sync result from the viseme task: shape << 8 | opening
    std::atomic<uint16_t> visemePose{0};

    // Idle breathing: each breath picks a depth; every 10-20 breaths is a deeper sigh, then a shallow recovery
    bool slowIdleAnimation = false;
    bool idleSigh = false;
    uint8_t breathsUntilSigh = 10;
    unsigned long exhaleMs = 0;  // exhale duration of the current breath
    uint16_t pauseEndMs = 0;     // hold at the top of the current breath

    bool angryBoopSettled = false;

    void applyState(MouthStateEnum newState, bool isPersistent, unsigned long durationMs);
    void breathe();
    void startBreath(uint16_t restMs);
    void angryBoop();
    void draw(FacePose pose);
    void talk();

    TaskHandle_t visemeTaskHandle = NULL;
    void startVisemeTask();
    static void visemeRenderingTask(void* parameter);
};
