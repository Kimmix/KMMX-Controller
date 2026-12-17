#include "MouthState.h"
#include <Arduino.h>

namespace {

// ---- Motions: how each expression enters and loops ----
constexpr Motion smooth  = {250, 900, 0, 0, Curve::Smooth};
constexpr Motion pop     = {300, 900, 0, 0, Curve::Smooth, Curve::Overshoot};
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
    {MouthStateEnum::POUT,     &mouthPoutClip,     &pop},
    {MouthStateEnum::DROOLING, &mouthDroolingClip, &breathe},
    {MouthStateEnum::ANGRY,    &mouthAngryClip,    &smooth},
    {MouthStateEnum::LOWER,    &mouthLowerClip,    &smooth},
    {MouthStateEnum::SHOCK,    &mouthShockClip,    &pop},
    {MouthStateEnum::SMALL,    &mouthSmallClip,    &smooth},
    {MouthStateEnum::WORRY,    &mouthWorryClip,    &smooth},
};

const Expression* findExpression(MouthStateEnum state) {
    for (const Expression& expression : expressions) {
        if (expression.state == state) return &expression;
    }
    return nullptr;
}

// ---- Idle: the mouth's half of each whole-face hint (IdleRhythm), in IdleLook order from Smile ----
struct Hint {
    const Clip* clip;
    float position;  // share of the clip's timeline
};
const Hint hints[] = {
    {&mouthWahClip, 0.3f},     // Smile
    {&mouthWahClip, 0.6f},     // Giggle
    {&mouthEhClip, 0.5f},      // Unimpressed
    {&mouthWorryClip, 0.35f},  // Sad
};
static_assert(sizeof(hints) / sizeof(hints[0]) == size_t(IdleLook::Sad) - size_t(IdleLook::Smile) + 1, "a hint per look");
constexpr uint16_t hintInMs = 300, hintOutMs = 250;

// ---- Angry boop: snarl open on AH, then settle a little ----
constexpr float angryBoopPeak = 19.0f / 59;
constexpr float angryBoopHold = 12.0f / 59;
constexpr uint16_t angryBoopOpenMs = 250;
constexpr uint16_t angryBoopSettleMs = 120;

// ---- Lip sync: a new mouth shape fades in over this long instead of jumping ----
constexpr uint16_t visemeFadeMs = 70;

bool inBoopRange(uint16_t proximity) {
    return proximity > boopMinThreshold && proximity < boopMaxThreshold;
}

}  // namespace

MouthState::MouthState(Hub75DMA* display, const IdleRhythm* rhythm, const FaceMotion* motion)
    : display(display), rhythm(rhythm), motion(motion) {}

void MouthState::startMic() {
    visemePose = 0;
    if (viseme.initMic()) startVisemeTask();
}

void MouthState::draw(FacePose pose) {
    if (pose.shape && jelly.amount() != 0) {
        // Stretch about the seam, where this half meets its mirror, so the two halves never pull apart
        pose.pivotX = mouthWidth;
        pose.pivotY = mouthHeight / 2.0f;
        jelly.apply(pose);
    }
    FacePose left, right;
    placeOnHead(motion->head(), pose, pose, mouthOffsetX, mouthOffsetY, FaceMotionConfig::mouthDepth, left, right,
                {motion->mouthSize, float(mouthWidth), mouthHeight / 2.0f});
    display->drawMouth(left, right);
}

void MouthState::wobble(const WobbleStyle& style) {
    jelly.kick(style, millis(), FaceMotionConfig::mouthWobbleDelayMs, FaceMotionConfig::mouthWobble);
}

void MouthState::update() {
    jelly.update(millis());
    if (customResetDuration > 0 && millis() - stateStartTime >= customResetDuration) {
        customResetDuration = 0;
        setState(prevState, false, 0);
        return;
    }

    switch (currentState) {
        case MouthStateEnum::IDLE:
            idle();
            return;
        case MouthStateEnum::BOOP:
            if (boopCompleted) {
                player.hold(Viseme::clip(Viseme::OH), Viseme::clip(Viseme::OH).last());
            } else if (inBoopRange(sensorData.proximity)) {
                draw(player.steer(ClipPlayer::proximityFraction(sensorData.proximity) * Viseme::clip(Viseme::OH).last()));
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
    draw(player.update());
}

void MouthState::setState(MouthStateEnum newState, bool isPersistent, unsigned long durationMs) {
    applyState(newState, isPersistent, durationMs);  // the player crossfades from whatever is showing
}

void MouthState::applyState(MouthStateEnum newState, bool isPersistent, unsigned long durationMs) {
    if (newState != MouthStateEnum::BOOP) boopCompleted = false;
    breathing = false;
    hintLook = rhythm->look().id;  // a hint already showing is not joined late

    if (const Expression* expression = findExpression(newState)) {
        player.play(*expression->clip, *expression->motion);
    } else if (newState == MouthStateEnum::ANGRYBOOP) {
        angryBoopSettled = false;
        player.glide(Viseme::clip(Viseme::AH), angryBoopPeak * Viseme::clip(Viseme::AH).last(), angryBoopOpenMs);
    } else if (newState == MouthStateEnum::IDLE) {
        player.exit();  // back to neutral along the expression; breathing starts from there
    }
    // TALKING follows the mic from the next update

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

// ---------------- Idle ----------------

void MouthState::idle() {
    // A whole-face hint: glide into the mouth's half of it, and back out when it ends
    const IdleRhythm::Look& look = rhythm->look();
    if (look.id != hintLook) {
        hintLook = look.id;
        if (look.look >= IdleLook::Smile) {
            const Hint& hint = hints[uint8_t(look.look) - uint8_t(IdleLook::Smile)];
            player.glide(*hint.clip, hint.position * hint.clip->last(), hintInMs);
            breathing = false;
        } else if (!breathing && player.currentClip() && player.pose() > 0) {
            player.glide(*player.currentClip(), 0, hintOutMs);
        }
    }

    // Breathing: once back at neutral (from an expression or a hint), join the breath when it is at rest
    if (!breathing && player.atNeutral() && rhythm->breath() == 0 && look.look < IdleLook::Smile) breathing = true;
    if (breathing) player.hold(mouthBreathClip, rhythm->breath() * mouthBreathClip.last());
    draw(player.update());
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
        player.hold(mouthBreathClip, 0, visemeFadeMs);  // closed: the idle rest frame
        return;
    }
    // Openings 1..openingSteps walk the shape's clip from its first frame to its last; a new shape fades in
    const Clip& clip = Viseme::clip(packed >> 8);
    player.hold(clip, float(opening - 1) / (Viseme::openingSteps - 1) * clip.last(), visemeFadeMs);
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
