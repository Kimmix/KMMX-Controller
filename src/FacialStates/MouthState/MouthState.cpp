#include "MouthState.h"
#include <Arduino.h>

namespace {

// ---- Motions: how each expression enters and loops ----
constexpr Motion smooth  = {250, 900, 0, 0, Curve::Smooth};
constexpr Motion boop    = {250, 900 * boopLoopDurationPercent / 100, 0, 0, Curve::Smooth};
constexpr Motion breathe = {250, 1500, 300, 400, Curve::Breathe};
constexpr Motion wah     = {800, 800, 200, 200, Curve::Smooth};
constexpr Motion hold    = {250, 0, 0, 0, Curve::Smooth};

// ---- Expressions that play a clip ----
struct Expression {
    MouthStateEnum state;
    const Clip* clip;
    const Motion* motion;
};

const Expression expressions[] = {
    {MouthStateEnum::BOOP,     &Viseme::clip(Viseme::OH), &boop},
    {MouthStateEnum::WAH,      &mouthWahClip,      &wah},
    {MouthStateEnum::EH,       &mouthEhClip,       &hold},
    {MouthStateEnum::POUT,     &mouthPoutClip,     &smooth},
    {MouthStateEnum::DROOLING, &mouthDroolingClip, &breathe},
    {MouthStateEnum::ANGRY,    &mouthAngryClip,    &smooth},
    {MouthStateEnum::LOWER,    &mouthLowerClip,    &smooth},
    {MouthStateEnum::SHOCK,    &mouthShockClip,    &smooth},
    {MouthStateEnum::SMALL,    &mouthSmallClip,    &smooth},
    {MouthStateEnum::WORRY,    &mouthWorryClip,    &smooth},
};

const Expression* findExpression(MouthStateEnum state) {
    for (const Expression& expression : expressions) {
        if (expression.state == state) return &expression;
    }
    return nullptr;
}

// ---- Idle breathing ----
struct Breath {
    uint16_t inhaleMs;
    uint16_t pauseEndMs;    // hold at the top
    uint16_t pauseStartMs;  // hold at rest
};
constexpr Breath normalBreath = {1500, 300, 400};
constexpr Breath slowBreath = {3500, 1600, 2200};
constexpr float shallowBreath = 51.0f / 59;  // normal breaths reach this far along the idle clip; sighs go to the end

// ---- Angry boop: snarl open on AH, then settle a little ----
constexpr float angryBoopPeak = 19.0f / 59;
constexpr float angryBoopHold = 12.0f / 59;
constexpr uint16_t angryBoopOpenMs = 250;
constexpr uint16_t angryBoopSettleMs = 120;

bool inBoopRange(uint16_t proximity) {
    return proximity > boopMinThreshold && proximity < boopMaxThreshold;
}

}  // namespace

MouthState::MouthState(Hub75DMA* display) : display(display) {}

void MouthState::startMic() {
    visemePose = 0;
    if (viseme.initMic()) startVisemeTask();
}

void MouthState::update() {
    if (isReturning) {
        display->drawMouth(player.update());
        if (player.atNeutral()) {
            isReturning = false;
            applyState(pendingState, pendingPersistent, pendingDuration);
        }
        return;
    }

    if (customResetDuration > 0 && millis() - stateStartTime >= customResetDuration) {
        customResetDuration = 0;
        setState(prevState, false, 0);
        return;
    }

    switch (currentState) {
        case MouthStateEnum::IDLE:
            breathe();
            break;
        case MouthStateEnum::BOOP:
            if (boopCompleted) {
                player.hold(Viseme::clip(Viseme::OH), Viseme::clip(Viseme::OH).last());
            } else if (inBoopRange(sensorData.proximity)) {
                display->drawMouth(player.steer(ClipPlayer::proximityFraction(sensorData.proximity) * Viseme::clip(Viseme::OH).last()));
                return;
            }
            break;
        case MouthStateEnum::ANGRYBOOP:
            angryBoop();
            break;
        case MouthStateEnum::TALKING:
            talk();
            break;
        default:
            break;
    }
    display->drawMouth(player.update());
}

void MouthState::setState(MouthStateEnum newState, bool isPersistent, unsigned long durationMs) {
    if (isReturning) {
        if (newState == currentState) {
            // Cancelled: carry on with the current expression from wherever the exit got to
            isReturning = false;
            if (findExpression(currentState)) player.resume();
        } else {
            pendingState = newState;
            pendingPersistent = isPersistent;
            pendingDuration = durationMs;
        }
        return;
    }

    // Play back to neutral first, so the next state starts from the same face
    if (newState != currentState && !player.atNeutral()) {
        player.exit();
        isReturning = true;
        pendingState = newState;
        pendingPersistent = isPersistent;
        pendingDuration = durationMs;
        return;
    }

    applyState(newState, isPersistent, durationMs);
}

void MouthState::applyState(MouthStateEnum newState, bool isPersistent, unsigned long durationMs) {
    if (newState != MouthStateEnum::BOOP) boopCompleted = false;

    if (const Expression* expression = findExpression(newState)) {
        player.play(*expression->clip, *expression->motion);
    } else if (newState == MouthStateEnum::ANGRYBOOP) {
        angryBoopSettled = false;
        player.glide(Viseme::clip(Viseme::AH), angryBoopPeak * Viseme::clip(Viseme::AH).last(), angryBoopOpenMs);
    }
    // IDLE starts its next breath and TALKING follows the mic from the next update

    currentState = newState;
    stateStartTime = millis();
    customResetDuration = durationMs;  // 0 = infinite

    if (isPersistent) {
        savePrevState(currentState);
    }
}

void MouthState::savePrevState(MouthStateEnum newState) {
    prevState = (newState == MouthStateEnum::BOOP || newState == MouthStateEnum::ANGRYBOOP) ? MouthStateEnum::IDLE : newState;
}

void MouthState::playPrevState() {
    setState(prevState, false, 0);
}

MouthStateEnum MouthState::getState() const {
    return currentState;
}

void MouthState::setSensorData(const SensorData& data) {
    sensorData = data;
}

void MouthState::setBoopCompleted(bool completed) {
    boopCompleted = completed;
    stateStartTime = millis();
    customResetDuration = 0;
}

void MouthState::releaseBoop(unsigned long durationMs) {
    boopCompleted = false;
    player.loop();
    stateStartTime = millis();
    customResetDuration = durationMs;
}

void MouthState::setSlowAnimation(bool slow) {
    slowIdleAnimation = slow;  // takes effect from the next breath
}

// ---------------- Idle breathing ----------------

void MouthState::breathe() {
    if (player.moving()) return;
    if (player.pose() > 0) {
        // At the top: hold, then a slower exhale back to rest
        player.glide(mouthDefaultClip, 0, exhaleMs, Curve::Breathe, pauseEndMs);
    } else {
        const Breath& base = slowIdleAnimation ? slowBreath : normalBreath;
        startBreath(base.pauseStartMs);
    }
}

void MouthState::startBreath(uint16_t restMs) {
    const Breath& base = slowIdleAnimation ? slowBreath : normalBreath;

    // A sigh comes every 10-20 breaths and is followed by one shallow recovery breath
    const bool recovery = idleSigh;
    idleSigh = !recovery && --breathsUntilSigh == 0;
    if (idleSigh) breathsUntilSigh = random(10, 21);

    // depth: 0 = normal breath, 1 = deepest sigh. Deeper breaths are a little slower and pause longer.
    const float depth = idleSigh ? 1.0f : recovery ? 0.0f : random(0, 9) / 8.0f;
    const unsigned long inhaleMs = base.inhaleMs * (90 + depth * 20) / 100;
    const float pauseScale = (75 + depth * 50) / 100;
    exhaleMs = inhaleMs * 1.4f * (idleSigh ? 1.2f : 1.0f);  // a relaxed exhale is slower than the inhale
    pauseEndMs = base.pauseEndMs * pauseScale * (idleSigh ? 2 : 1);

    const float pose = (shallowBreath + (1 - shallowBreath) * depth) * mouthDefaultClip.last();
    player.glide(mouthDefaultClip, pose, inhaleMs, Curve::Breathe, restMs * pauseScale);
}

// ---------------- Boop / lip sync ----------------

void MouthState::angryBoop() {
    if (!angryBoopSettled && !player.moving()) {
        angryBoopSettled = true;
        player.glide(Viseme::clip(Viseme::AH), angryBoopHold * Viseme::clip(Viseme::AH).last(), angryBoopSettleMs);
    }
}

void MouthState::talk() {
    const uint16_t packed = visemePose;
    const uint8_t opening = packed & 0xFF;
    if (opening == 0) {
        player.hold(mouthDefaultClip, 0);  // closed: the idle rest frame
        return;
    }
    // Openings 1..openingSteps walk the shape's strip from its first frame to its last
    const Clip& clip = Viseme::clip(packed >> 8);
    player.hold(clip, float(opening - 1) / (Viseme::openingSteps - 1) * clip.last());
}

void MouthState::startVisemeTask() {
    Serial.println(F("Start viseme task..."));
    if (xTaskCreatePinnedToCore(visemeRenderingTask, "VisemeTask", 4096, this, 2, &visemeTaskHandle, 0) != pdPASS)
        viseme.taskFailed();
}

void MouthState::visemeRenderingTask(void* parameter) {
    auto* mouthState = static_cast<MouthState*>(parameter);
    while (true) {
        const bool talking = mouthState->getState() == MouthStateEnum::TALKING;
        const Viseme::Pose pose = mouthState->viseme.renderViseme(talking);
        mouthState->visemePose = uint16_t(pose.shape << 8 | pose.opening);
        if (mouthState->viseme.snapshot().status.mic == LipSync::MicState::ReadError)
            vTaskDelay(pdMS_TO_TICKS(20));
    }
}
