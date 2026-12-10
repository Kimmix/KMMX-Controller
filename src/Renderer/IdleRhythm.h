#pragma once
#include <stdint.h>

// Where the face looks while idle. EyeState maps each look to an eye pose and a gaze; the last four are whole-face
// hints, which MouthState plays too.
enum class IdleLook : uint8_t { Centre, Side, SlightUp, Up, SlightSharp, Sharp, Smile, Giggle, Unimpressed, Sad };

namespace IdleRhythmConfig {
// One breath: inhale, hold at the top, exhale, rest. Each picks a depth (0 = normal, 1 = a sigh); deeper breaths are
// a little slower and hold longer. Every 10-20 breaths is a sigh, then one shallow recovery breath.
struct BreathTiming {
    uint16_t inhaleMs, holdMs, restMs;
};
constexpr BreathTiming awakeBreath = {1500, 300, 400};
constexpr BreathTiming asleepBreath = {3500, 1600, 2200};
constexpr float exhaleRatio = 1.4f;          // a relaxed exhale is slower than the inhale
constexpr float sighExhaleRatio = 1.2f, sighHoldRatio = 2.0f;
constexpr float shallowBreath = 51.0f / 59;  // how high a normal breath goes, as a share of a sigh's
constexpr uint8_t sighMinBreaths = 10, sighMaxBreaths = 20;

// Looks: each holds a while, then the next. Off centre, often back to centre; a clip look (up, sharp) is often
// followed by a small correction to its sibling; now and then a whole-face hint, only between breaths.
constexpr uint16_t lookMinMs = 900, lookMaxMs = 2600;
constexpr uint16_t correctionMinMs = 250, correctionMaxMs = 800;
constexpr uint8_t backToCentrePercent = 45;
constexpr uint8_t correctionPercent = 50;
constexpr uint16_t hintGapMs = 15000;  // at least this long between hints
constexpr uint8_t hintPercent = 15;    // of breaths (once the gap has passed)
constexpr uint16_t hintMinMs = 1200, hintMaxMs = 2200;

// Blinks: on a timer, but they wait for the start of an exhale or the rest between breaths, never mid-inhale, and
// not through a sigh. A big glance often blinks as it goes. Now and then a timed blink, looking ahead, is a wink.
constexpr uint16_t blinkExhaleWindowMs = 300;  // how far into an exhale a waiting blink may still land
constexpr uint8_t glanceBlinkPercent = 35;
constexpr uint8_t winkPercent = 8;
}  // namespace IdleRhythmConfig

/**
 * One conductor for everything the face does while idle, so it moves as one creature: a single breath (the mouth
 * breathes it, the eyes stretch with it, a sigh sinks the eyelids), and one schedule of looks, blinks, winks and
 * whole-face hints, tied to each other and to the breath. EyeState and MouthState play what it says; it draws
 * nothing. Pure logic: no Arduino, so the host tests drive it with their own clock.
 */
class IdleRhythm {
public:
    enum class Phase : uint8_t { Inhale, Hold, Exhale, Rest };

    // The current look. x, y: the gaze for Side and Sharp looks, -1..1 (+x toward the canvas's right, +y up).
    // id changes with every new look.
    struct Look {
        IdleLook look = IdleLook::Centre;
        float x = 0, y = 0;
        uint16_t id = 0;
    };

    void seed(uint32_t value) { random = value ? value : 1; }

    // Once per frame. asleep: slow breaths, no looks or blinks. eyesIdle: the eyes are free to look and blink (not
    // showing an expression); otherwise the look returns to centre and blinks wait.
    void update(unsigned long now, bool asleep, bool eyesIdle);

    // How deep into a breath the face is: 0 = at rest, 1 = the top of a sigh.
    float breath() const { return breathNow; }
    Phase phase() const { return phaseNow; }
    // Through a sigh's exhale the eyelids sink and lift again: 0 = open, 1 = as low as they go.
    float sighLid() const { return lidNow; }

    const Look& look() const { return lookNow; }
    // Changes with every blink cue; wink() says whether that cue is a wink: 0 = a blink, 1 = left eye, 2 = right.
    uint16_t blinkId() const { return blinks; }
    uint8_t wink() const { return winkSide; }

private:
    uint32_t random = 0x2545F491u;
    bool started = false;

    // Breath
    Phase phaseNow = Phase::Rest;
    unsigned long phaseStart = 0, phaseEnd = 0;
    uint16_t inhaleMs = 0, holdMs = 0, exhaleMs = 0, restMs = 0;
    float top = 0, breathNow = 0, lidNow = 0;
    bool sigh = false, recovery = false;
    uint8_t breathsUntilSigh = IdleRhythmConfig::sighMinBreaths;
    bool slow = false;

    // Looks
    Look lookNow;
    unsigned long nextLook = 0, hintUntil = 0, lastHint = 0;
    bool corrected = false, hinting = false;

    // Blinks
    unsigned long nextBlink = 0;
    bool blinkDue = false;
    uint16_t blinks = 0;
    uint8_t winkSide = 0;

    void startBreath(unsigned long now);
    void enterPhase(Phase next, unsigned long now);
    void setLook(IdleLook look, float x, float y);
    void nextLookStep(unsigned long now);
    void blink(unsigned long now, uint8_t side);
    unsigned long blinkInterval();

    uint32_t next();
    uint32_t below(uint32_t n) { return next() % n; }
    float unit() { return (next() >> 8) / 16777216.0f; }  // 0..1
};
