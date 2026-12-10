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

// ---- Idle glances: a pose part-way along a clip, as a fraction of its timeline ----
struct IdleLook {
    const Clip* clip;
    float position;      // 0 = neutral, 1 = last frame
    uint8_t correction;  // look to switch to for a small correction glance (0 = none)
};

const IdleLook idleLooks[] = {
    {nullptr,             0.00f, 0},  // 0: neutral
    {&eyeUpClip,          0.21f, 2},  // 1: slight look up
    {&eyeUpClip,          0.47f, 1},  // 2: look up
    {&eyeLookSharpClip,   0.21f, 4},  // 3: slight sharp look
    {&eyeLookSharpClip,   0.47f, 3},  // 4: sharp look
    {&eyeGiggleClip,      0.28f, 0},  // 5: hint of giggle
    {&eyeUnimpressedClip, 0.28f, 7},  // 6: slightly unimpressed
    {&eyeUnimpressedClip, 0.40f, 6},  // 7: unimpressed
    {&eyeSadClip,         0.37f, 0},  // 8: hint of sad
    {&eyeSmileClip,       0.19f, 0},  // 9: hint of smile
};

constexpr uint16_t glanceMs = 180;          // neutral -> glance
constexpr uint16_t correctionMs = 120;      // glance -> correction glance
constexpr uint16_t glanceReturnMs = 150;    // glance -> neutral
constexpr unsigned long fullSleepCloseMs = 30000;

bool inBoopRange(uint16_t proximity) {
    return proximity > boopMinThreshold && proximity < boopMaxThreshold;
}

// Bitmap faces can't blend with a clip: the eye plays back to neutral before switching to one.
bool isBitmapState(EyeStateEnum state) {
    return state == EyeStateEnum::HEART || state == EyeStateEnum::GOOGLY;
}

}  // namespace

EyeState::EyeState(Hub75DMA* display) : display(display), startSleepTime(millis()) {
    nextIdleAction = millis() + 1000;  // First idle glance after 1s
    nextBlink = millis() + 3000;       // First blink after 3s
    motion.seed(esp_random());
}

void EyeState::draw(FacePose pose) {
    motion.apply(pose);
    display->drawEye(pose);
}

void EyeState::update() {
    // Boop: the eyes drift together toward the snout as the hand closes in, and stay together while it touches
    const bool booping = currentState == EyeStateEnum::BOOP;
    motion.setApproach(booping && boopCompleted                  ? 1
                       : booping && inBoopRange(sensorData.proximity) ? ClipPlayer::proximityFraction(sensorData.proximity)
                                                                    : 0);
    motion.update(sensorData, currentState == EyeStateEnum::IDLE && !isReturning, millis());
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
        case EyeStateEnum::HEART:
            draw(eyeHeart);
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
    // A bitmap face (heart, googly) can't blend with a clip: play back to neutral first, then switch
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
    idleLook = 0;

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
    motion.wobble(style);
}

void EyeState::releaseBoop(unsigned long durationMs) {
    boopCompleted = false;
    player.loop();
    stateStartTime = millis();
    customResetDuration = durationMs;
}

// ---------------- Idle ----------------

void EyeState::idleFace() {
    const FacePose open = player.update();
    if (winkStart) {
        drawWink(open);
        return;
    }
    draw(open);
    updateIdleLook();
    checkAndTriggerBlink();
}

void EyeState::updateIdleLook() {
    const unsigned long now = millis();
    if (now < nextIdleAction) return;

    if (idleLook == 0) {
        // Glance somewhere: mostly small looks, sometimes a hint of an expression
        const uint32_t expression = esp_random() % 100;
        idleLook = expression < 80 ? 1 + (esp_random() % 4)
                   : expression < 95 ? ((esp_random() % 2) ? 5 : 9)
                                     : 6 + (esp_random() % 3);
        idleCorrected = false;
        const IdleLook& look = idleLooks[idleLook];
        player.glide(*look.clip, look.position * look.clip->last(), glanceMs);
        nextIdleAction = now + glanceMs + 600 + (esp_random() % 1200);
        return;
    }

    const IdleLook& look = idleLooks[idleLook];
    if (!idleCorrected && look.correction && (esp_random() % 100) < 65) {
        // Small correction glance along the same clip
        idleLook = look.correction;
        idleCorrected = true;
        const IdleLook& corrected = idleLooks[idleLook];
        player.glide(*corrected.clip, corrected.position * corrected.clip->last(), correctionMs);
        nextIdleAction = now + correctionMs + 250 + (esp_random() % 550);
        return;
    }

    // Back to neutral, then blink
    player.glide(*look.clip, 0, glanceReturnMs);
    idleLook = 0;
    nextIdleAction = now + glanceReturnMs + 5000 + (esp_random() % 7000);
    nextBlink = now + glanceReturnMs;
}

// ---------------- Blink ----------------

void EyeState::checkAndTriggerBlink() {
    // Blink only from the neutral face; a blink due during a glance waits until it returns
    if (millis() < nextBlink || idleLook != 0 || player.moving()) return;

    // Next blink: 10% quick (1-3s), 70% normal (5-7.5s), 20% long (10-20s)
    const uint32_t interval = esp_random() % 100;
    nextBlink = millis() + (interval < 10 ? 1000 + esp_random() % 2000
                            : interval < 80 ? 5000 + esp_random() % 2500
                                            : 10000 + esp_random() % 10000);

    // Speed: very fast / fast / normal / slow / very slow, weighted toward normal
    static const uint16_t blinkSpeeds[] = {100, 120, 150, 200, 250};
    static const uint8_t blinkWeights[] = {15, 25, 35, 15, 10};
    uint32_t pick = esp_random() % 100;
    uint8_t speed = 0;
    while (pick >= blinkWeights[speed]) pick -= blinkWeights[speed++];
    blinkMs = blinkSpeeds[speed];

    // Now and then a wink instead: the idle face carries it, no state change
    if (esp_random() % 100 < FaceMotionConfig::winkChancePercent) {
        winkStart = millis();
        winkRight = esp_random() & 1;
        return;
    }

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
    FacePose shut(eyeBlinkClip, closed * eyeBlinkClip.last());
    FacePose squint(eyeBlinkClip, closed * winkOtherShare * eyeBlinkClip.last());
    motion.apply(shut);
    motion.apply(squint);
    if (winkRight) display->drawEyes(squint, shut);
    else display->drawEyes(shut, squint);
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
