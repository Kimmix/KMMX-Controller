#pragma once
#include <Arduino.h>
#include "Clip.h"

// Easing for a move. Enter, exit and glides always use Smooth; a Motion picks the loop's curve.
enum class Curve : uint8_t {
    Smooth,   // ease in-out (cubic blended with linear)
    Bounce,   // accelerates into the target, rebounds a little, settles
    Breathe,  // quintic ease; moves toward loopStart (exhale) run 1.4x slower
};

// How an expression plays its clip.
struct Motion {
    uint16_t enterMs;       // neutral -> last frame
    uint16_t loopMs;        // one swing across the loop region; 0 = hold the last frame
    uint16_t pauseEndMs;    // hold at the last frame between swings
    uint16_t pauseStartMs;  // hold at loopStart between swings
    Curve curve;            // loop easing
};

/**
 * Plays one clip at a time for one face feature (eye or mouth).
 *
 * Every move starts from the pose the previous one ended on, so nothing pops:
 *   play()   enter from neutral (frame 0) to the last frame, then loop or hold
 *   resume() keep entering from the current pose (e.g. after a cancelled exit)
 *   loop()   start the loop from the current pose
 *   exit()   return to neutral; atNeutral() once there
 *   glide() move to any pose and hold it, optionally after a delay (idle glances, blink, sleep, breathing)
 *   steer() follow a target pose at a limited speed, then keep entering (boop)
 * update() returns the two neighbouring frames and a blend weight to draw.
 */
class ClipPlayer {
public:
    // rest: the one-frame neutral clip shown before any clip plays (eyeRestClip, mouthRestClip).
    explicit ClipPlayer(const Clip& rest) : rest(&rest) {}

    void play(const Clip& clip, const Motion& motion);
    void resume();
    void loop();
    void exit();
    void glide(const Clip& clip, float targetPose, uint16_t ms, Curve curve = Curve::Smooth, uint16_t delayMs = 0);
    AnimFrame steer(float targetPose);
    void hold(const Clip& clip, float pose);

    AnimFrame update();

    bool moving() const { return phase != Phase::Hold; }
    bool atNeutral() const { return !moving() && currentPose <= 0; }
    float pose() const { return currentPose; }
    float lastPose() const { return clip ? clip->last() : 0; }
    const Clip* currentClip() const { return clip; }

    static float ease(float t, Curve curve);

    // Boop: how far along the strip a hand at this proximity reading should push the pose (0-1, smoothstep).
    static float proximityFraction(uint16_t proximity);

private:
    enum class Phase : uint8_t { Hold, Enter, Loop, Exit, Glide };

    static constexpr uint16_t exitMs = 250;        // full strip back to neutral
    static constexpr uint16_t steerFullMs = 380;   // steer crosses the whole strip in this time at most

    const Clip* rest;
    const Clip* clip = nullptr;
    Motion motion = {};
    Phase phase = Phase::Hold;

    float currentPose = 0;
    float from = 0, to = 0;
    unsigned long moveStart = 0;   // may be in the future: the move waits (loop pauses)
    unsigned long moveMs = 0;
    Curve moveCurve = Curve::Smooth;
    unsigned long lastSteer = 0;

    void startMove(Phase next, float target, unsigned long ms, Curve curve, unsigned long delayMs = 0);
    void setClip(const Clip& next);
    void nextSwing();
    AnimFrame frame() const { return clip ? clip->at(currentPose) : rest->at(0); }
};
