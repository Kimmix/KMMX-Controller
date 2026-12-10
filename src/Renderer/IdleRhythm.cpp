#include "IdleRhythm.h"

using namespace IdleRhythmConfig;

namespace {
float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
// Quintic smootherstep, as ClipPlayer's Breathe curve: zero speed and acceleration at both ends. Clamped: rounding
// can land a hair past 1, which would leave the breath just below 0 after an exhale.
float ease(float t) { return clamp01(t * t * t * (t * (t * 6 - 15) + 10)); }
bool reached(unsigned long now, unsigned long at) { return (long)(now - at) >= 0; }
}  // namespace

uint32_t IdleRhythm::next() {
    // xorshift32: plenty for picking timings and looks
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    return random;
}

void IdleRhythm::update(unsigned long now, bool asleep, bool eyesIdle) {
    slow = asleep;  // takes effect from the next breath
    if (!started) {
        started = true;
        restMs = awakeBreath.restMs;
        enterPhase(Phase::Rest, now);
        nextBlink = now + blinkInterval();
        nextLook = now + lookMinMs;
        lastHint = now;
    }

    // Breath: step through every phase that has ended, at the moment it ended (a long frame may cross several).
    while (reached(now, phaseEnd)) {
        const unsigned long at = phaseEnd;
        switch (phaseNow) {
            case Phase::Inhale: enterPhase(Phase::Hold, at); break;
            case Phase::Hold: enterPhase(Phase::Exhale, at); break;
            case Phase::Exhale:
                enterPhase(Phase::Rest, at);
                // Now and then a whole-face hint between breaths: the rest stretches to hold it.
                if (eyesIdle && !asleep && !sigh && at - lastHint >= hintGapMs && below(100) < hintPercent) {
                    static const IdleLook hints[] = {IdleLook::Smile, IdleLook::Giggle, IdleLook::Unimpressed, IdleLook::Sad};
                    setLook(hints[below(4)], 0, 0);
                    hinting = true;
                    lastHint = at;
                    hintUntil = at + hintMinMs + below(hintMaxMs - hintMinMs);
                    phaseEnd = hintUntil + restMs;
                    nextLook = hintUntil;
                }
                break;
            case Phase::Rest: startBreath(at); break;
        }
    }
    const float t = clamp01(float(now - phaseStart) / float(phaseEnd - phaseStart > 0 ? phaseEnd - phaseStart : 1));
    breathNow = phaseNow == Phase::Inhale ? top * ease(t)
                : phaseNow == Phase::Hold ? top
                : phaseNow == Phase::Exhale ? top * (1 - ease(t))
                                            : 0;
    lidNow = sigh && phaseNow == Phase::Exhale ? ease(t < 0.5f ? 2 * t : 2 - 2 * t) : 0;

    // Looks and blinks only while the eyes are free; otherwise back to centre, and the timers wait.
    if (asleep || !eyesIdle) {
        if (lookNow.look != IdleLook::Centre) setLook(IdleLook::Centre, 0, 0);
        hinting = corrected = blinkDue = false;
        if (reached(now, nextBlink)) nextBlink = now + blinkInterval();
        if (reached(now, nextLook)) nextLook = now + lookMinMs;
        return;
    }

    if (hinting && reached(now, hintUntil)) {
        hinting = false;
        setLook(IdleLook::Centre, 0, 0);
        nextLook = now + lookMinMs + below(lookMaxMs - lookMinMs);
    }
    const bool sighing = sigh && phaseNow != Phase::Rest;  // looks and blinks wait out a sigh
    if (!hinting && !sighing && reached(now, nextLook)) nextLookStep(now);

    if (reached(now, nextBlink)) blinkDue = true;
    const bool window = phaseNow == Phase::Rest || (phaseNow == Phase::Exhale && now - phaseStart < blinkExhaleWindowMs);
    if (blinkDue && window && !sighing && !hinting) {
        const bool wink = lookNow.look == IdleLook::Centre && below(100) < winkPercent;
        blink(now, wink ? 1 + below(2) : 0);
    }
}

void IdleRhythm::startBreath(unsigned long now) {
    const BreathTiming& base = slow ? asleepBreath : awakeBreath;
    recovery = sigh;
    sigh = !recovery && --breathsUntilSigh == 0;
    if (sigh) breathsUntilSigh = sighMinBreaths + below(sighMaxBreaths - sighMinBreaths + 1);

    const float depth = sigh ? 1.0f : recovery ? 0.0f : below(9) / 8.0f;
    const float pause = 0.75f + 0.5f * depth;
    inhaleMs = uint16_t(base.inhaleMs * (0.9f + 0.2f * depth));
    exhaleMs = uint16_t(inhaleMs * exhaleRatio * (sigh ? sighExhaleRatio : 1));
    holdMs = uint16_t(base.holdMs * pause * (sigh ? sighHoldRatio : 1));
    restMs = uint16_t(base.restMs * pause);
    top = shallowBreath + (1 - shallowBreath) * depth;
    enterPhase(Phase::Inhale, now);

    if (sigh) {
        // The whole face settles for a sigh: back to centre, and no new looks until it is over.
        if (lookNow.look != IdleLook::Centre) setLook(IdleLook::Centre, 0, 0);
        corrected = false;
        nextLook = now + inhaleMs + holdMs + exhaleMs;
    }
}

void IdleRhythm::enterPhase(Phase next, unsigned long now) {
    phaseNow = next;
    phaseStart = now;
    phaseEnd = now + (next == Phase::Inhale ? inhaleMs : next == Phase::Hold ? holdMs : next == Phase::Exhale ? exhaleMs : restMs);
}

void IdleRhythm::setLook(IdleLook look, float x, float y) {
    lookNow.look = look;
    lookNow.x = x;
    lookNow.y = y;
    ++lookNow.id;
}

void IdleRhythm::nextLookStep(unsigned long now) {
    const IdleLook current = lookNow.look;
    const bool clipLook = current >= IdleLook::SlightUp && current <= IdleLook::Sharp;
    unsigned long hold = lookMinMs + below(lookMaxMs - lookMinMs);

    if (current != IdleLook::Centre && below(100) < backToCentrePercent) {
        setLook(IdleLook::Centre, 0, 0);
        corrected = false;
    } else if (clipLook && !corrected && below(100) < correctionPercent) {
        // A small correction to the sibling look, quickly
        static const IdleLook sibling[] = {IdleLook::Up, IdleLook::SlightUp, IdleLook::Sharp, IdleLook::SlightSharp};
        setLook(sibling[uint8_t(current) - uint8_t(IdleLook::SlightUp)], lookNow.x, lookNow.y);
        corrected = true;
        hold = correctionMinMs + below(correctionMaxMs - correctionMinMs);
    } else {
        corrected = false;
        const float side = below(2) ? 1.0f : -1.0f;
        const uint32_t pick = below(100);
        if (pick < 60) setLook(IdleLook::Side, side * (0.4f + 0.6f * unit()), (unit() * 2 - 1) * 0.35f);
        else if (pick < 72) setLook(IdleLook::SlightUp, 0, 0);
        else if (pick < 80) setLook(IdleLook::Up, 0, 0);
        else if (pick < 92) setLook(IdleLook::SlightSharp, side, 0);
        else setLook(IdleLook::Sharp, side, 0);
        const IdleLook look = lookNow.look;
        const bool big = look == IdleLook::Up || look == IdleLook::Sharp || (look == IdleLook::Side && (lookNow.x > 0.6f || lookNow.x < -0.6f));
        if (big && below(100) < glanceBlinkPercent) blink(now, 0);  // eyes blink on a big move, as real ones do
    }
    nextLook = now + hold;
}

void IdleRhythm::blink(unsigned long now, uint8_t side) {
    ++blinks;
    winkSide = side;
    blinkDue = false;
    nextBlink = now + blinkInterval();
}

unsigned long IdleRhythm::blinkInterval() {
    // 10% quick (1-3 s), 70% normal (5-7.5 s), 20% long (10-20 s)
    const uint32_t kind = below(100);
    return kind < 10 ? 1000 + below(2000) : kind < 80 ? 5000 + below(2500) : 10000 + below(10000);
}
