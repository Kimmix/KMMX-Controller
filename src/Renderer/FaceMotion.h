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
}  // namespace FaceMotionConfig

/**
 * Whole-shape movement layered on the eye clips, so the face looks alive between expressions: gaze that
 * follows head tilt and makes small glances while idle, a slow breathing stretch, and squash and stretch on
 * bumps. Horizontal gaze moves the shape; vertical gaze, breathing and squash scale it about the pivot (the
 * bottom of the eye), so the eye stays planted on its lower edge.
 */
class FaceMotion {
public:
    FaceMotion(float pivotX, float pivotY) : pivotX(pivotX), pivotY(pivotY) {}

    // Once per frame. idle: allowed to glance around. A SensorData with no accelerometer (all zero) holds still.
    void update(const SensorData& sensors, bool idle, unsigned long now);
    // Adds the movement to a clip pose; bitmaps are left alone.
    void apply(FacePose& pose) const;
    void seed(uint32_t value) { random = value ? value : 1; }

    float gazeX() const;     // pixels, + = toward the canvas's right
    float lift() const;      // share of height, + = taller (looking up)
    float squash() const { return squashAmount; }  // + = shorter and wider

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

    uint32_t next();
    float uniform(float lo, float hi) { return lo + (hi - lo) * (next() >> 8) / 16777216.0f; }
};
