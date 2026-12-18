#pragma once
#include <Arduino.h>
#include "config.h"

enum class BoopEvent {
    IDLE,
    APPROACHING,
    COMPLETED,
    HELD,
    TOO_CLOSE,
    LOCKED_OUT,
    RELEASED,
    INCOMPLETE_RELEASE
};

struct BoopResult {
    BoopEvent event = BoopEvent::IDLE;
    float speed = 0.0f;               // COMPLETED: 1 = arrived within 100 ms, 0 = took boopMaxDuration or more
    unsigned long approachMs = 0;    // COMPLETED: how long the hand took from first detection to the boop
};

class Boop {
   private:
    enum class State { IDLE, APPROACHING, HELD, RELEASING, TOO_CLOSE };

    State state = State::IDLE;
    unsigned long approachStartedAt = 0;
    unsigned long tooCloseStartedAt = 0;

    static constexpr unsigned long disableAfterTooCloseMs = 10000;

    static float speedFor(unsigned long elapsed);

   public:
    void reset() { state = State::IDLE; }
    BoopResult update(uint16_t proximity, unsigned long now = millis());
};
