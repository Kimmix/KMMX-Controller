#pragma once
#include <Arduino.h>
#include "Clip.h"
#include "VectorRasterizer.h"

// Easing for a move. Exits use Smooth; a Motion picks the enter and loop curves.
enum class Curve : uint8_t {
    Smooth,     // ease in-out (cubic blended with linear)
    Bounce,     // accelerates into the target, rebounds a little, settles
    Breathe,    // quintic ease; moves toward loopStart (exhale) run 1.4x slower
    Overshoot,  // fast start, runs about 10% past the target, settles back (the clip extrapolates past its end)
};

// How an expression plays its clip.
struct Motion {
    uint16_t enterMs;       // neutral -> last frame
    uint16_t loopMs;        // one swing across the loop region; 0 = hold the last frame
    uint16_t pauseEndMs;    // hold at the last frame between swings
    uint16_t pauseStartMs;  // hold at loopStart between swings
    Curve curve;            // loop easing
    Curve enter = Curve::Smooth;  // enter easing
};

/**
 * Plays one clip at a time for one face feature (eye or mouth).
 *
 * Every move starts from the pose the previous one ended on, so nothing pops. Switching to another clip (or
 * replaying one) while the face isn't neutral crossfades: the shape that was showing fades out over the new
 * clip's own movement, so one expression morphs straight into the next.
 *   play()   enter from neutral (frame 0) to the last frame, then loop or hold
 *   resume() keep entering from the current pose (e.g. after a cancelled exit)
 *   loop()   start the loop from the current pose
 *   exit()   return to neutral; atNeutral() once there
 *   glide() move to any pose and hold it, optionally after a delay (idle glances, blink, sleep, breathing)
 *   steer() follow a target pose at a limited speed, then keep entering (boop)
 * update() returns the clip and pose to draw.
 */
class ClipPlayer {
public:
    // rest: the one-key neutral clip shown before any clip plays (eyeNeutralClip, mouthNeutralClip).
    explicit ClipPlayer(const Clip& rest) : rest(&rest) {}

    void play(const Clip& clip, const Motion& motion);
    void resume();
    void loop();
    void exit();
    void glide(const Clip& clip, float targetPose, uint16_t ms, Curve curve = Curve::Smooth, uint16_t delayMs = 0);
    FacePose steer(float targetPose);
    void hold(const Clip& clip, float pose, uint16_t fadeMs = crossfadeMs);

    FacePose update();

    static constexpr uint16_t crossfadeMs = 220;  // how long the previous shape takes to fade out

    bool moving() const { return phase != Phase::Hold || fadeWeight() > 0; }
    bool atNeutral() const { return !moving() && currentPose <= 0; }
    float pose() const { return currentPose; }
    float lastPose() const { return clip ? clip->last() : 0; }
    const Clip* currentClip() const { return clip; }

    static float ease(float t, Curve curve);

    // Boop: how far along the clip a hand at this proximity reading should push the pose (0-1, smoothstep).
    static float proximityFraction(uint16_t proximity);

private:
    enum class Phase : uint8_t { Hold, Enter, Loop, Exit, Glide };

    static constexpr uint16_t exitMs = 250;        // whole clip back to neutral
    static constexpr uint16_t steerFullMs = 380;   // steer crosses the whole clip in this time at most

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

    // The shape fading out: the points that were showing when the clip changed.
    float fromPoints[VectorRasterizer::maxAnchors * 6];
    unsigned long fadeStart = 0;
    uint16_t fadeMs = 0;  // 0 = no fade
    uint16_t fadeId = 0;

    void startMove(Phase next, float target, unsigned long ms, Curve curve, unsigned long delayMs = 0);
    void setClip(const Clip& next, uint16_t fadeMs = crossfadeMs);
    void fadeFromShowing(uint16_t ms);
    float fadeWeight() const;
    void nextSwing();
    FacePose frame() const;
};
