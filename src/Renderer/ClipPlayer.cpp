#include "ClipPlayer.h"
#include <algorithm>
#include <cmath>
#include "config.h"

void ClipPlayer::play(const Clip& next, const Motion& nextMotion) {
    fadeFromShowing(crossfadeMs);
    clip = &next;
    motion = nextMotion;
    currentPose = 0;
    startMove(Phase::Enter, clip->last(), motion.enterMs, motion.enter);
}

void ClipPlayer::loop() {
    if (!clip || motion.loopMs == 0 || clip->loopStart >= clip->last()) {
        phase = Phase::Hold;
        return;
    }
    nextSwing();
}

void ClipPlayer::exit() {
    if (!clip || currentPose <= 0) {
        currentPose = 0;
        phase = Phase::Hold;
        return;
    }
    startMove(Phase::Exit, 0, exitMs * currentPose / clip->last(), Curve::Smooth);
}

void ClipPlayer::glide(const Clip& next, float targetPose, uint16_t ms, Curve curve, uint16_t delayMs) {
    setClip(next);
    startMove(Phase::Glide, std::min(std::max(targetPose, 0.0f), (float)clip->last()), ms, curve, delayMs);
}

FacePose ClipPlayer::steer(float targetPose) {
    if (!clip) return frame();
    const unsigned long now = millis();
    const unsigned long dt = std::min<unsigned long>(now - lastSteer, 4UL * renderFrameMs);
    lastSteer = now;

    const float last = clip->last();
    const float maxStep = last * dt / steerFullMs;
    currentPose += std::min(std::max(targetPose - currentPose, -maxStep), maxStep);

    resume();  // letting go continues smoothly into the loop
    return frame();
}

void ClipPlayer::resume() {
    if (!clip) return;
    const float last = clip->last();
    const float remaining = last > 0 ? (last - currentPose) / last : 0;
    startMove(Phase::Enter, last, motion.enterMs * remaining, Curve::Smooth);
}

float ClipPlayer::proximityFraction(uint16_t proximity) {
    const uint16_t clamped = std::min(std::max(proximity, boopMinThreshold), boopMaxThreshold);
    const float progress = float(clamped - boopMinThreshold) / (boopMaxThreshold - boopMinThreshold);
    return progress * progress * (3.0f - 2.0f * progress);
}

void ClipPlayer::hold(const Clip& next, float pose, uint16_t fadeMs) {
    setClip(next, fadeMs);
    currentPose = std::min(std::max(pose, 0.0f), (float)clip->last());
    phase = Phase::Hold;
}

FacePose ClipPlayer::update() {
    if (phase == Phase::Hold) return frame();

    const unsigned long now = millis();
    if ((long)(now - moveStart) < 0) return frame();  // waiting out a loop pause

    const float t = moveMs ? float(now - moveStart) / moveMs : 1.0f;
    if (t < 1.0f) {
        currentPose = from + (to - from) * ease(t, moveCurve);
        return frame();
    }

    currentPose = to;
    switch (phase) {
        case Phase::Enter: loop(); break;
        case Phase::Loop: nextSwing(); break;
        default: phase = Phase::Hold; break;
    }
    return frame();
}

void ClipPlayer::startMove(Phase next, float target, unsigned long ms, Curve curve, unsigned long delayMs) {
    phase = next;
    from = currentPose;
    to = target;
    moveMs = ms;
    moveCurve = curve;
    moveStart = millis() + delayMs;
}

void ClipPlayer::setClip(const Clip& next, uint16_t ms) {
    if (clip == &next) return;
    fadeFromShowing(ms);
    clip = &next;
    currentPose = 0;  // every clip starts at the neutral pose
}

void ClipPlayer::fadeFromShowing(uint16_t ms) {
    const float showing = fadeWeight();
    if (showing <= 0 && currentPose == 0) return;  // neutral: pose 0 of every clip is the same shape
    // What is on screen now, including a fade still in progress, becomes the shape that fades out.
    VectorRasterizer::sample(clip ? *clip : *rest, currentPose, fromPoints, showing);
    fadeStart = millis();
    fadeMs = ms;
    ++fadeId;
}

float ClipPlayer::fadeWeight() const {
    if (fadeMs == 0) return 0;
    const float t = float(millis() - fadeStart) / fadeMs;
    return t >= 1 ? 0 : 1 - ease(t, Curve::Smooth);
}

FacePose ClipPlayer::frame() const {
    FacePose shown = clip ? FacePose(*clip, currentPose) : FacePose(*rest, 0);
    const float weight = fadeWeight();
    if (weight > 0) {
        shown.from = fromPoints;
        shown.fromWeight = weight;
        shown.fromId = fadeId;
    }
    return shown;
}

void ClipPlayer::nextSwing() {
    const float last = clip->last();
    const float start = clip->loopStart;
    const float span = last - start;
    const bool atEnd = currentPose >= last - 0.01f;
    const float target = atEnd ? start : last;

    float ms = motion.loopMs * std::fabs(target - currentPose) / span;
    if (atEnd && motion.curve == Curve::Breathe) ms *= 1.4f;  // a relaxed exhale is slower than the inhale
    const uint16_t pauseMs = atEnd ? motion.pauseEndMs : currentPose <= start + 0.01f ? motion.pauseStartMs : 0;
    startMove(Phase::Loop, target, ms, motion.curve, pauseMs);
}

float ClipPlayer::ease(float t, Curve curve) {
    switch (curve) {
        case Curve::Bounce: {
            // Falls into the target by t = 0.6, rebounds 8% of the way back, and settles. Position is continuous.
            constexpr float contact = 0.6f;
            constexpr float depth = 0.08f;
            if (t < contact) {
                const float u = t / contact;
                return u * u;
            }
            const float u = (t - contact) / (1.0f - contact);
            return 1.0f - 4.0f * depth * u * (1.0f - u);
        }

        case Curve::Breathe:
            // Quintic smootherstep: zero velocity and acceleration at both ends.
            return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);

        case Curve::Overshoot: {
            // Back ease-out: peaks about 10% past the target near t = 0.6, then settles onto it.
            constexpr float c1 = 1.70158f, c3 = c1 + 1;
            const float u = t - 1;
            return 1 + c3 * u * u * u + c1 * u * u;
        }

        case Curve::Smooth:
        default: {
            // Cubic ease in-out blended 50/50 with linear: soft ends without stalling.
            float eased;
            if (t < 0.5f) {
                eased = 4.0f * t * t * t;
            } else {
                const float f = 2.0f * t - 2.0f;
                eased = 0.5f * f * f * f + 1.0f;
            }
            return t * 0.5f + eased * 0.5f;
        }
    }
}
