#include "EyeState.h"
#include <Arduino.h>
#include <algorithm>

namespace {

// ---- Motions: how each expression enters and loops ----
constexpr Motion smooth  = {250, 900, 0, 0, Curve::Smooth};
constexpr Motion smile   = {700, 900, 300, 12, Curve::Smooth};
constexpr Motion playful = {250, 900, 300, 12, Curve::Smooth};
constexpr Motion bounce  = {250, 1000, 0, 300, Curve::Bounce, Curve::Overshoot};
constexpr Motion pop     = {300, 900, 0, 0, Curve::Smooth, Curve::Overshoot};
constexpr Motion popHold = {300, 0, 0, 0, Curve::Smooth, Curve::Overshoot};
constexpr Motion boop    = {250, 1000 * boopLoopDurationPercent / 100, 0, 300, Curve::Bounce};
constexpr Motion hold    = {250, 0, 0, 0, Curve::Smooth};

// ---- Expressions that play a clip ----
struct Expression {
    EyeStateEnum state;
    const Clip* clip;
    const Motion* motion;
    unsigned long autoResetMs;  // return to the previous state after this long (0 = stay)
};

const Expression expressions[] = {
    {EyeStateEnum::BOOP,        &eyeArrowClip,       &boop,    2500},
    {EyeStateEnum::ARROW,       &eyeArrowClip,       &bounce,  0},
    {EyeStateEnum::OEYE,        &eyeCircleClip,      &pop,     0},
    {EyeStateEnum::HEART,       &eyeHeartClip,       &popHold, 0},
    {EyeStateEnum::SMILE,       &eyeSmileClip,       &smile,   0},
    {EyeStateEnum::ANGRY,       &eyeAngryClip,       &hold,    0},
    {EyeStateEnum::SAD,         &eyeSadClip,         &smooth,  3000},
    {EyeStateEnum::CRY,         &eyeCryClip,         &smooth,  0},
    {EyeStateEnum::DOUBTED,     &eyeDoubtedClip,     &smooth,  0},
    {EyeStateEnum::ROUNDED,     &eyeRoundedClip,     &bounce,  0},
    {EyeStateEnum::SHARP,       &eyeSharpClip,       &hold,    0},
    {EyeStateEnum::GIGGLE,      &eyeGiggleClip,      &playful, 0},
    {EyeStateEnum::UNIMPRESSED, &eyeUnimpressedClip, &smooth,  0},
};

const Expression* findExpression(EyeStateEnum state) {
    for (const Expression& expression : expressions) {
        if (expression.state == state) return &expression;
    }
    return nullptr;
}

// ---- Idle looks (IdleRhythm picks them): the eye pose and gaze for each, in IdleLook order ----
struct LookPose {
    const Clip* clip;  // nullptr: the neutral shape
    float position;    // how far along the clip, as a share of its timeline
    float gazeX;       // sideways gaze, share of glancePx, times the look's own x (Side, Sharp)
    float lift;        // vertical gaze, share of glanceLift (+ = up); Side uses the look's own y
    uint16_t moveMs;
};

const LookPose lookPoses[] = {
    {nullptr, 0, 0, 0, 150},                                  // Centre
    {nullptr, 0, 1, 0, FaceMotionConfig::glanceMoveMs},       // Side: a quick glance, shape unchanged
    {&eyeUpClip, 0.21f, 0, 0.5f, 180},                        // SlightUp
    {&eyeUpClip, 0.47f, 0, 1, 180},                           // Up
    {&eyeLookSharpClip, 0.21f, 0.3f, 0, 180},                 // SlightSharp
    {&eyeLookSharpClip, 0.47f, 0.6f, 0, 180},                 // Sharp
    {&eyeSmileClip, 0.19f, 0, 0, 300},                        // Smile (whole face)
    {&eyeGiggleClip, 0.28f, 0, 0, 300},                       // Giggle (whole face)
    {&eyeUnimpressedClip, 0.34f, 0, 0, 300},                  // Unimpressed (whole face)
    {&eyeSadClip, 0.37f, 0, -0.4f, 300},                      // Sad (whole face): the eyes drop a little
};
static_assert(sizeof(lookPoses) / sizeof(lookPoses[0]) == size_t(IdleLook::Sad) + 1, "a pose for every look");

constexpr unsigned long fullSleepCloseMs = 30000;

bool inBoopRange(uint16_t proximity) {
    return proximity > boopMinThreshold && proximity < boopMaxThreshold;
}

// The googly face is a bitmap and can't blend with a clip: the eye plays back to neutral before switching to it.
bool isBitmapState(EyeStateEnum state) {
    return state == EyeStateEnum::GOOGLY;
}

}  // namespace

EyeState::EyeState(Hub75DMA* display, const IdleRhythm* rhythm, FaceMotion* motion)
    : display(display), rhythm(rhythm), motion(motion), startSleepTime(millis()) {}

// Both eyes on the head, each from its own pose (the same, but for a wink).
void EyeState::drawPair(FacePose left, FacePose right) {
    motion->applyEye(left);
    motion->applyEye(right);
    FacePose placedLeft, placedRight;
    placeOnHead(motion->head(), left, right, eyeOffsetX, eyeOffsetY, FaceMotionConfig::eyeDepth, placedLeft, placedRight,
                {motion->eyeSize, eyeWidth / 2.0f, eyeHeight / 2.0f});
    display->drawEyes(placedLeft, placedRight);
}

void EyeState::update() {
    // Boop: the eyes drift together toward the snout as the hand closes in, and stay together while it touches
    const bool booping = currentState == EyeStateEnum::BOOP;
    motion->setApproach(booping && boopCompleted                  ? 1
                       : booping && inBoopRange(sensorData.proximity) ? ClipPlayer::proximityFraction(sensorData.proximity)
                                                                    : 0);
    followGaze((currentState == EyeStateEnum::IDLE || currentState == EyeStateEnum::BLINK) && !isReturning);
    if (isReturning) {
        draw(player.update());
        if (player.atNeutral()) {
            isReturning = false;
            applyState(pendingState, pendingPersistent, pendingDuration);
        }
        return;
    }

    // Auto-reset: a custom duration wins, otherwise the expression's own (not while a boop is held)
    const Expression* expression = findExpression(currentState);
    const unsigned long resetMs = customResetDuration ? customResetDuration
                                  : expression && !boopCompleted ? expression->autoResetMs
                                                                 : 0;
    if (resetMs && millis() - stateStartTime >= resetMs) {
        customResetDuration = 0;
        setState(prevState, false, 0);
        return;
    }

    switch (currentState) {
        case EyeStateEnum::IDLE:
            idleFace();
            return;
        case EyeStateEnum::BLINK:
            blink();
            return;
        case EyeStateEnum::GOOGLY:
            renderGooglyEye();
            return;
        case EyeStateEnum::SLEEP:
            sleepFace();
            return;
        case EyeStateEnum::BOOP:
            if (boopCompleted) {
                player.hold(eyeArrowClip, eyeArrowClip.last());
            } else if (inBoopRange(sensorData.proximity)) {
                draw(player.steer(ClipPlayer::proximityFraction(sensorData.proximity) * eyeArrowClip.last()));
                return;
            }
            break;
        default:
            break;
    }
    draw(player.update());
}

void EyeState::setState(EyeStateEnum newState, bool isPersistent, unsigned long durationMs) {
    // The googly face can't blend with a clip: play back to neutral first, then switch
    if (isBitmapState(newState) && !player.atNeutral()) {
        if (!isReturning) player.exit();
        isReturning = true;
        pendingState = newState;
        pendingPersistent = isPersistent;
        pendingDuration = durationMs;
        return;
    }
    isReturning = false;
    applyState(newState, isPersistent, durationMs);  // a clip crossfades from whatever is showing
}

void EyeState::applyState(EyeStateEnum newState, bool isPersistent, unsigned long durationMs) {
    if (newState != EyeStateEnum::BOOP) boopCompleted = false;
    blinkResumeAt = 0;
    winkStart = 0;
    reapplyLook = false;
    shapeLook = rhythm->look().id;  // a look from before the expression is not replayed

    if (const Expression* expression = findExpression(newState)) {
        player.play(*expression->clip, *expression->motion);
    } else if (newState == EyeStateEnum::SLEEP) {
        resetSleepFace();
        player.hold(eyeSleepClip, 0);
    } else if (newState == EyeStateEnum::BLINK) {
        blinkCount = 0;
        shouldDoubleBlink = false;
        startBlink();
    } else if (newState == EyeStateEnum::IDLE) {
        player.exit();  // back to neutral along the expression; glances and blinks start from there
    }

    currentState = newState;
    stateStartTime = millis();
    customResetDuration = durationMs;  // 0 = use the expression's auto-reset

    if (isPersistent) {
        savePrevState(currentState);
    }
}

void EyeState::savePrevState(EyeStateEnum newState) {
    prevState = newState == EyeStateEnum::BOOP ? EyeStateEnum::IDLE : newState;
}

void EyeState::playPrevState() {
    setState(prevState, false, 0);  // Restore previous state (temporary, manual control)
    resetSleepFace();
}

EyeStateEnum EyeState::getState() const {
    return currentState;
}

void EyeState::setSensorData(const SensorData& data) {
    sensorData = data;
}

void EyeState::setBoopCompleted(bool completed) {
    boopCompleted = completed;
    stateStartTime = millis();
    customResetDuration = 0;
}

void EyeState::wobble(const WobbleStyle& style) {
    motion->wobble(style);
}

void EyeState::releaseBoop(unsigned long durationMs) {
    boopCompleted = false;
    player.loop();
    stateStartTime = millis();
    customResetDuration = durationMs;
}

// ---------------- Idle ----------------

void EyeState::idleFace() {
    // A blink cue: the blink takes over (BLINK state) and reopens into the current look. A wink needs the neutral eye.
    if (rhythm->blinkId() != seenBlink) {
        seenBlink = rhythm->blinkId();
        if (!winkStart && rhythm->wink() && player.atNeutral()) {
            winkStart = millis();
            winkRight = rhythm->wink() == 2;
        } else if (!winkStart) {
            beginBlink();
            draw(player.update());
            return;
        }
    }

    // A new look's shape (its gaze is already on the way: followGaze). A look with no shape of its own lets the eye
    // settle back to neutral once whatever it is playing (a look, a return from an expression) has finished.
    const IdleRhythm::Look& look = rhythm->look();
    const LookPose& pose = lookPoses[uint8_t(look.look)];
    if (!winkStart && pose.clip && (look.id != shapeLook || reapplyLook)) {
        player.glide(*pose.clip, pose.position * pose.clip->last(), pose.moveMs);
    } else if (!winkStart && !pose.clip && !player.moving() && !player.atNeutral() && player.currentClip()) {
        player.glide(*player.currentClip(), 0, pose.moveMs);
    }
    shapeLook = look.id;
    reapplyLook = false;

    const FacePose open = player.update();
    if (winkStart) {
        drawWink(open);
        return;
    }
    // Through a sigh the eyelids sink a little and lift again (from the neutral eye only)
    const float lid = rhythm->sighLid();
    if (lid > 0 && player.atNeutral()) {
        draw(FacePose(eyeBlinkClip, lid * FaceMotionConfig::sighLid * eyeBlinkClip.last()));
        return;
    }
    draw(open);
}

// The gaze half of a look, while the eyes are free (idle or blinking); otherwise back to centre.
void EyeState::followGaze(bool free) {
    using namespace FaceMotionConfig;
    if (!free) {
        if (glancing) motion->glance(0, 0, lookPoses[0].moveMs);
        glancing = false;
        return;
    }
    const IdleRhythm::Look& look = rhythm->look();
    if (look.id == seenLook) return;
    seenLook = look.id;
    const LookPose& pose = lookPoses[uint8_t(look.look)];
    const float lift = look.look == IdleLook::Side ? look.y : pose.lift;
    motion->glance(pose.gazeX * look.x * glancePx, lift * glanceLift, pose.moveMs);
    glancing = look.look != IdleLook::Centre;
}

// ---------------- Blink ----------------

void EyeState::beginBlink() {
    // Speed: very fast / fast / normal / slow / very slow, weighted toward normal
    static const uint16_t blinkSpeeds[] = {100, 120, 150, 200, 250};
    static const uint8_t blinkWeights[] = {15, 25, 35, 15, 10};
    uint32_t pick = esp_random() % 100;
    uint8_t speed = 0;
    while (pick >= blinkWeights[speed]) pick -= blinkWeights[speed++];
    blinkMs = blinkSpeeds[speed];

    shouldDoubleBlink = (esp_random() % 100) < 10;
    blinkCount = 0;
    blinkResumeAt = 0;
    startBlink();
    currentState = EyeStateEnum::BLINK;
}

void EyeState::startBlink() {
    // Lids close faster than they open: 40% of the blink closing, 60% opening
    blinkClosing = true;
    player.play(eyeBlinkClip, Motion{uint16_t(blinkMs * 2 / 5), 0, 0, 0, Curve::Smooth});
}

void EyeState::blink() {
    draw(player.update());
    const unsigned long now = millis();

    // Between double-blink halves: hold the open eye without blocking the render task
    if (blinkResumeAt != 0) {
        if ((long)(now - blinkResumeAt) >= 0) {
            blinkResumeAt = 0;
            startBlink();
        }
        return;
    }

    if (player.moving()) return;

    if (blinkClosing) {
        blinkClosing = false;
        player.glide(eyeBlinkClip, 0, blinkMs * 3 / 5);
        return;
    }

    if (shouldDoubleBlink && blinkCount == 0) {
        // Pause between the two blinks: 30% rapid (50-100ms), 40% normal (100-150ms), 30% slow (150-250ms)
        const uint32_t pause = esp_random() % 100;
        blinkCount = 1;
        blinkResumeAt = now + (pause < 30 ? 50 + esp_random() % 50
                               : pause < 70 ? 100 + esp_random() % 50
                                            : 150 + esp_random() % 100);
        return;
    }

    blinkCount = 0;
    shouldDoubleBlink = false;
    currentState = EyeStateEnum::IDLE;
    reapplyLook = true;
}

// ---------------- Wink ----------------

void EyeState::drawWink(const FacePose& open) {
    using namespace FaceMotionConfig;
    const unsigned long t = millis() - winkStart;
    auto smooth = [](float x) { return x * x * (3 - 2 * x); };
    float closed;  // 0 = open, 1 = shut
    if (t < winkCloseMs) closed = smooth(float(t) / winkCloseMs);
    else if (t < winkCloseMs + winkHoldMs) closed = 1;
    else if (t < winkCloseMs + winkHoldMs + winkOpenMs) closed = 1 - smooth(float(t - winkCloseMs - winkHoldMs) / winkOpenMs);
    else {
        winkStart = 0;
        draw(open);
        return;
    }
    // The blink clip starts from the neutral pose, which is where an idle wink starts
    const FacePose shut(eyeBlinkClip, closed * eyeBlinkClip.last());
    const FacePose squint(eyeBlinkClip, closed * winkOtherShare * eyeBlinkClip.last());
    if (winkRight) drawPair(squint, shut);
    else drawPair(shut, squint);
}

// ---------------- Sleep ----------------

void EyeState::sleepFace() {
    const unsigned long now = millis();
    if ((long)(now - nextSleepStep) >= 0) {
        // Drift toward the time-based closed amount in uneven steps, for a drowsy rhythm
        const unsigned long stepMs = 300 + (esp_random() % 200);
        const float closed = std::min(1.0f, float(now + stepMs - startSleepTime) / fullSleepCloseMs);
        player.glide(eyeSleepClip, closed * eyeSleepClip.last(), stepMs);
        nextSleepStep = now + stepMs;
    }
    draw(player.update());
}

void EyeState::resetSleepFace() {
    startSleepTime = millis();
    nextSleepStep = startSleepTime;
}

void EyeState::renderGooglyEye() {
    draw(eyeGoogly);
    googlyEye.renderEye(sensorData.accelZ, sensorData.accelX);
    display->drawEyePupil(eyePupil, googlyEye.x, googlyEye.y);
}
