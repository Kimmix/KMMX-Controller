#include "Boop.h"

float Boop::speedFor(unsigned long elapsed) {
    if (elapsed <= 100) return 1.0f;
    if (elapsed >= boopMaxDuration) return 0.0f;
    return 1.0f - static_cast<float>(elapsed - 100) / (boopMaxDuration - 100);
}

BoopResult Boop::update(uint16_t proximity, unsigned long now, const Visor::Snapshot* tof) {
    const auto full = tof ? tof->settings.full : boopMaxThreshold;
    const auto activation = tof ? tof->settings.activation : boopMinThreshold;
    const auto release = tof ? tof->settings.release : boopMinThreshold;
    if (tof) {
        const bool active = state != State::IDLE;
        if (active && (tof->status == 3 || now - activeSince >= 5000)) {
            state = State::IDLE;
            waitingForClear = true;
            clearing = false;
            return {BoopEvent::TIMEOUT};
        }
        if (waitingForClear || active) {
            // Out-of-range measurements can mean an empty visor. Stale data
            // cannot establish that a hand has actually moved away.
            if (tof->status != 3 && proximity <= release) {
                if (!clearing) clearSince = now;
                clearing = true;
                if (now - clearSince < 100) return {BoopEvent::IDLE};
                clearing = waitingForClear = false;
                const bool incomplete = state == State::APPROACHING;
                state = State::IDLE;
                if (!active) return {BoopEvent::IDLE};
                return {incomplete ? BoopEvent::INCOMPLETE_RELEASE : BoopEvent::RELEASED};
            }
            clearing = false;
            if (waitingForClear) return {BoopEvent::IDLE};
        }
        if (tof->status != 1) return {BoopEvent::IDLE};
        if (!active) activeSince = now;
    }
    switch (state) {
        case State::IDLE:
            if (proximity >= 1023) {
                state = State::TOO_CLOSE;
                tooCloseStartedAt = now;
                return {BoopEvent::TOO_CLOSE};
            }
            if (proximity >= full) {
                state = State::HELD;
                return {BoopEvent::COMPLETED, 1.0f};
            }
            if (proximity > activation) {
                state = State::APPROACHING;
                approachStartedAt = now;
                return {BoopEvent::APPROACHING};
            }
            return {BoopEvent::IDLE};

        case State::APPROACHING:
            if (proximity >= full) {
                state = State::HELD;
                return {BoopEvent::COMPLETED, speedFor(now - approachStartedAt), now - approachStartedAt};
            }
            if (proximity <= release) {
                state = State::IDLE;
                return {BoopEvent::INCOMPLETE_RELEASE};
            }
            return {BoopEvent::APPROACHING};

        case State::HELD:
            if (proximity < full) {
                state = State::RELEASING;
                return {BoopEvent::IDLE};
            }
            return {BoopEvent::HELD};

        case State::RELEASING:
            if (proximity >= full) {
                state = State::HELD;
                return {BoopEvent::COMPLETED, 1.0f};
            }
            if (proximity <= release) {
                state = State::IDLE;
                return {BoopEvent::RELEASED};
            }
            return {BoopEvent::IDLE};

        case State::TOO_CLOSE:
            if (proximity >= 1023) {
                if (!tof && now - tooCloseStartedAt >= disableAfterTooCloseMs) {
                    state = State::IDLE;
                    return {BoopEvent::LOCKED_OUT};
                }
                return {BoopEvent::TOO_CLOSE};
            }
            if (tof) {
                state = State::RELEASING;
                return {BoopEvent::IDLE};
            }
            if (proximity < full) {
                state = State::IDLE;
                return {BoopEvent::RELEASED};
            }
            state = State::HELD;
            return {BoopEvent::HELD};

    }

    return {BoopEvent::IDLE};
}
