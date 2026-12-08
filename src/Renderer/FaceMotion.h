#pragma once
#include <stdint.h>
#include "Clip.h"
#include "Types/SensorData.h"

// Tuning for FaceMotion. Sizes are in pixels or as a share of the shape's height.
namespace FaceMotionConfig {
// Gaze follows head tilt: gravity across the accelerometer's X (sideways on the panel) and Z (up and down).
// Flip a sign if the eyes look the wrong way on the panel.
constexpr float tiltSignX = 1.0f;
constexpr float tiltSignY = 1.0f;
constexpr float tiltGazePx = 2.0f;     // sideways shift with gravity fully across the panel (90 deg tilt)
constexpr float tiltLift = 0.08f;      // vertical gaze: taller (up) or shorter (down) at 90 deg tilt
constexpr float maxGazePx = 1.5f;      // tilt and glances together
constexpr float maxLift = 0.06f;
constexpr float gazeFollowSec = 0.2f;  // how quickly the gaze follows a tilt

// Idle glances: small quick eye movements every few seconds, half of them back to centre.
constexpr uint16_t glanceMinMs = 1200, glanceMaxMs = 3500;
constexpr uint16_t glanceMoveMs = 70;
constexpr float glancePx = 1.0f;
constexpr float glanceLift = 0.03f;

// Breathing: a slow stretch up and down.
constexpr uint16_t breathMs = 4200;
constexpr float breathDepth = 0.012f;

// Squash and stretch: a spring pushed by changes in acceleration (steps, nods, taps).
constexpr float squashHz = 4.5f;
constexpr float squashDamping = 0.25f;     // share of critical damping: low = wobbly
constexpr float squashPerMs2 = 0.012f;     // squash per m/s^2 of sudden acceleration
constexpr float squashDeadband = 0.4f;     // m/s^2 of sensor noise to ignore
constexpr float maxSquash = 0.12f;
constexpr float squashBaselineSec = 0.35f; // how quickly "normal" acceleration adapts (gravity, slow moves)

// Boop: the eyes drift together toward the snout as a hand closes in, then wobble like jelly when the heart flies.
constexpr float approachPx = 3.0f;         // inward shift with the hand at the closest boop distance
constexpr float approachSec = 0.06f;       // following a closing hand
constexpr float approachReturnSec = 0.18f; // drifting back apart
constexpr float wobbleHz = 6.0f;
constexpr float wobbleDamping = 0.08f;     // share of critical damping: low = jiggles for longer (~1.5 s)
constexpr float wobbleAmount = 0.12f;      // first swing of a full-strength wobble, as a share of the height
constexpr float maxWobble = 0.2f;
// The mouth wobbles with the eyes, a little smaller and a beat later, so the face reads as jelly, not one sheet.
constexpr float mouthWobble = 0.75f;
constexpr uint16_t mouthWobbleDelayMs = 60;
}  // namespace FaceMotionConfig

/**
 * A jelly wobble: a lightly damped spring that squashes and stretches a shape after a kick, for about 1.5 s.
 * The eyes have one inside FaceMotion; the mouth has its own.
 */
class Jelly {
public:
    // Starts (or adds to) a wobble; 1 = full strength. delayMs: start this much later.
    void kick(float strength, unsigned long now, uint16_t delayMs = 0);
    // Once per frame.
    void update(unsigned long now);
    // + = shorter and wider; exactly 0 once settled, so a still shape stays cached.
    float amount() const { return value; }
    // Squashes or stretches the pose about its pivot by the current amount.
    void apply(FacePose& pose) const;

private:
    float value = 0, speed = 0;
    float pending = 0;  // strength of a kick still waiting for its delay
    unsigned long pendingAt = 0, last = 0;
    bool started = false;
};

/**
 * Whole-shape movement layered on the eye clips, so the face looks alive between expressions: gaze that
 * follows head tilt and makes small glances while idle, a slow breathing stretch, squash and stretch on
 * bumps, and for a boop: the eyes drifting together as a hand closes in, then a jelly wobble. Horizontal gaze
 * moves the shape; vertical gaze, breathing, squash and wobble scale it about the pivot (the bottom of the eye),
 * so the eye stays planted on its lower edge.
 */
class FaceMotion {
public:
    FaceMotion(float pivotX, float pivotY) : pivotX(pivotX), pivotY(pivotY) {}

    // Once per frame. idle: allowed to glance around. A SensorData with no accelerometer (all zero) holds still.
    void update(const SensorData& sensors, bool idle, unsigned long now);
    // Adds the movement to a clip pose; bitmaps are left alone.
    void apply(FacePose& pose) const;
    void seed(uint32_t value) { random = value ? value : 1; }
    // How close a hand is for a boop: 0 = none, 1 = at the closest boop distance. The eyes follow it smoothly.
    void setApproach(float closeness) { approachTarget = closeness < 0 ? 0 : closeness > 1 ? 1 : closeness; }
    // Starts (or adds to) a jelly wobble; 1 = a full boop.
    void wobble(float strength);

    float gazeX() const;     // pixels, + = toward the canvas's right
    float lift() const;      // share of height, + = taller (looking up)
    float squash() const { return squashAmount; }  // + = shorter and wider
    float approach() const { return approachNow * FaceMotionConfig::approachPx; }  // pixels inward, toward the snout
    float jelly() const { return wobbling.amount(); }  // + = shorter and wider

private:
    float pivotX, pivotY;
    unsigned long last = 0;
    bool started = false;
    uint32_t random = 0x9E3779B9u;

    float tiltX = 0, tiltLift = 0;  // smoothed tilt gaze
    float glanceFromX = 0, glanceFromLift = 0, glanceToX = 0, glanceToLift = 0;
    unsigned long glanceStart = 0, nextGlance = 0;
    float glanceX = 0, glanceLiftNow = 0;
    float breath = 0;

    float baseline = 0;  // slow-moving acceleration magnitude
    float squashAmount = 0, squashSpeed = 0;

    float approachTarget = 0, approachNow = 0;
    Jelly wobbling;

    uint32_t next();
    float uniform(float lo, float hi) { return lo + (hi - lo) * (next() >> 8) / 16777216.0f; }
};
