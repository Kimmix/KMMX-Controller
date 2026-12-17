#pragma once
#include <stdint.h>
#include "Clip.h"
#include "Types/SensorData.h"

// Tuning for FaceMotion. Sizes are in pixels or as a share of the shape's height.
namespace FaceMotionConfig {
// The head: the eyes, nose and mouth move as one face (HeadPose), shifted, rolled and scaled about this point on
// the left panel: on the seam (x 64, where the panels mirror), between the eyes and the mouth.
constexpr float headPivotX = 64, headPivotY = 16;

// Gaze follows head tilt: gravity across the accelerometer's X (sideways on the panel) and Z (up and down).
// Flip a sign if the face looks the wrong way on the panel.
constexpr float tiltSignX = 1.0f;
constexpr float tiltSignY = 1.0f;
constexpr float tiltGazePx = 6.0f;     // sideways shift with gravity fully across the panel (90 deg tilt)
constexpr float tiltLift = 0.14f;      // vertical gaze: taller (up) or shorter (down) at 90 deg tilt
constexpr float maxGazePx = 5.0f;      // tilt and glances together
constexpr float maxLift = 0.12f;
constexpr float gazeFollowSec = 0.15f;  // how quickly the gaze follows a tilt
// Vertical gaze moves the face as well as stretching the eyes: all the way up (maxLift) raises it maxRisePx, all
// the way down lowers it maxDropPx.
constexpr float maxRisePx = 2.5f, maxDropPx = 1.5f;
// Tilt also rolls the face: its lower part hangs toward gravity, this far with gravity fully across the panel.
constexpr float rollSign = 1.0f;       // flip if the face rolls the wrong way on the suit
constexpr float maxRollRad = 0.087f;   // 5 degrees
// Glances: the eyes dart there, and the face follows on a soft spring (no overshoot), turning glanceHeadShare of
// the way; the eyes lead it by up to eyeGazePx on their own.
constexpr float glanceHeadShare = 0.7f;
constexpr float eyeGazePx = 2.0f;
constexpr float headFollowHz = 1.2f;  // settles in about half a second
// A turn (yaw) reads as perspective: the side the face turns away from (the near side) widens by this much, the far
// side narrows, at a full turn (maxTurnPx of turn or glance).
constexpr float yawScale = 0.06f;
// Depth: how much of a turn's or nod's lag each feature takes. The snout sits out front and swings most.
constexpr float eyeDepth = 1.0f, noseDepth = 1.15f, mouthDepth = 0.9f;

// Head turns and nods (gyro): the face lags behind a quick turn on a spring and swings back past centre when it
// stops, so it reads as having depth. Flip a sign if the face swings the wrong way on the suit.
constexpr float turnSign = 1.0f;          // gyro Y: the head's up axis (gravity lies along -Y when upright)
constexpr float nodSign = 1.0f;           // gyro X: the panel's sideways axis
constexpr float turnPxPerRadS = 1.5f;     // lag per rad/s of turning
constexpr float maxTurnPx = 4.0f;
constexpr float nodPxPerRadS = 1.0f;
constexpr float maxNodPx = 1.5f;
constexpr float headDeadband = 0.15f;     // rad/s of gyro noise and drift to ignore
constexpr float headSpringHz = 3.0f;
constexpr float headSpringDamping = 0.45f;  // share of critical damping: swings back past centre a little

// Wink (IdleRhythm picks when): one eye closes, holds, and opens; the other eye squints a little.
constexpr uint16_t winkCloseMs = 110, winkHoldMs = 260, winkOpenMs = 190;
constexpr float winkOtherShare = 0.15f;    // how far the open eye closes, as a share of a blink
// Sigh (IdleRhythm::sighLid): how far the eyelids sink at the deepest, as a share of a blink.
constexpr float sighLid = 0.35f;

// Idle glances (IdleRhythm picks when and where; EyeState passes them on): a full glance's size.
constexpr uint16_t glanceMoveMs = 70;   // a quick sideways glance
constexpr float glancePx = 3.0f;
constexpr float glanceLift = 0.06f;

// Drift: the face floats in a slow, smooth wander, all the time. Two slow waves per axis with unrelated periods,
// so it never visibly repeats.
constexpr float driftPxX = 1.5f, driftPxY = 0.5f;     // furthest it wanders from centre
constexpr uint16_t driftXSlowMs = 7300, driftXFastMs = 3100;
constexpr uint16_t driftYSlowMs = 6100, driftYFastMs = 2600;

// Breathing: the face stretches taller with its one breath (IdleRhythm), this much at the top of a sigh.
constexpr float breathDepth = 0.025f;

// Squash and stretch: a spring pushed by changes in acceleration (steps, nods, taps).
constexpr float squashHz = 4.5f;
constexpr float squashDamping = 0.25f;     // share of critical damping: low = wobbly
constexpr float squashPerMs2 = 0.02f;     // squash per m/s^2 of sudden acceleration
constexpr float squashDeadband = 0.4f;     // m/s^2 of sensor noise to ignore
constexpr float maxSquash = 0.18f;
constexpr float squashBaselineSec = 0.35f; // how quickly "normal" acceleration adapts (gravity, slow moves)

// Boop: the eyes drift together toward the snout as a hand closes in, then wobble like jelly when the heart flies.
constexpr float approachPx = 4.5f;         // inward shift with the hand at the closest boop distance
constexpr float approachSec = 0.06f;       // following a closing hand
constexpr float approachReturnSec = 0.18f; // drifting back apart
constexpr float wobbleHz = 6.0f;           // a medium wobble (WobbleStyle's defaults)
constexpr float wobbleDamping = 0.08f;     // share of critical damping: low = jiggles for longer
constexpr float wobbleAmount = 0.16f;      // first swing of a strength-1 wobble, as a share of the height
constexpr float maxWobble = 0.28f;

// How fast the hand arrived shapes the wobble: a quick jab wobbles big, firm (fast jiggle) and long; a slow
// press small, soft (slow sway) and short. Every boop also varies a little at random.
constexpr uint16_t wobbleFastMs = 100;     // arriving this quickly or quicker: the strongest wobble
constexpr uint16_t wobbleSlowMs = 1000;    // this slowly or slower: the gentlest
constexpr float wobbleCurve = 1.7f;        // spreads everyday boops (150-500 ms) out; 400 ms lands near the middle
constexpr float wobbleMinStrength = 0.4f;  // strength runs 0.4 (gentlest) .. 1 (strongest)
constexpr float wobbleMinHz = 4.0f, wobbleMaxHz = 8.0f;
constexpr float wobbleMinSec = 0.45f, wobbleMaxSec = 1.0f;  // until it has died down to about 5%
constexpr float wobbleJitter = 0.15f;      // +-15% on strength and jiggle speed, per boop
// The mouth wobbles with the eyes, a little smaller and a beat later, so the face reads as jelly, not one sheet.
constexpr float mouthWobble = 0.75f;
constexpr uint16_t mouthWobbleDelayMs = 60;
constexpr float noseWobble = 1.3f;                // the nose takes the poke: first and biggest
constexpr uint16_t noseWobbleDelayMs = 0;

// The nose rides on the mouth: it follows the top edge of the mouth next to the seam by a share of how far that
// edge has moved from the neutral mouth's, and squashes a little when an opening mouth pushes it up. Its wings (the
// outer ends) lift or droop with the mouth's expression (the table in NoseState.cpp). Both move on a spring, so a
// mouth snapping open pops the nose up past its mark and it settles back.
constexpr float noseFollow = 0.45f;         // share of the mouth's movement
constexpr float maxNoseShiftPx = 2.2f;     // either way, before the spring's overshoot
constexpr float maxNoseMovePx = 2.6f;      // either way, with the overshoot
constexpr float maxNoseWingsPx = 1.4f;     // how far the outer ends may lift or droop, with the overshoot
constexpr float noseSpringHz = 5.0f;
constexpr float noseSpringDamping = 0.4f;  // share of critical damping: about 25% overshoot
constexpr float noseSquash = 0.1f;         // shorter (and half that wider) when pushed up noseSquashFullPx or more
constexpr float noseSquashFullPx = 1.0f;
constexpr int noseFollowColumns = 6;       // mouth columns next to the seam that the nose reads
// Boop: the nose winces as the hand closes in (scrunched shorter, wings tucked up), takes the poke as a big squash,
// and springs back wobbling more than the rest of the face.
constexpr float noseScrunch = 0.15f;       // shorter with the hand at the closest boop distance
constexpr float noseScrunchWingsPx = 0.8f;
constexpr float maxNoseSquash = 0.2f;      // pushed up and scrunched together
}  // namespace FaceMotionConfig

// Where the face has drifted to at this time, in pixels (+x = toward the canvas's right, +y = down).
struct Drift { float x, y; };
Drift faceDrift(unsigned long now);

// How a wobble moves: its size (strength), how fast it jiggles (hz) and how quickly it dies down (damping).
struct WobbleStyle {
    float strength = 1;
    float hz = FaceMotionConfig::wobbleHz;
    float damping = FaceMotionConfig::wobbleDamping;  // share of critical damping
};

// The wobble for a boop whose hand took approachMs to arrive. random: any value, it picks the per-boop variation.
WobbleStyle wobbleForBoop(unsigned long approachMs, uint32_t random);

// Where the top edge of a shape is, in pixels from the top of its coverage buffer (sub-pixel, from anti-aliasing),
// averaged over the first `columns` columns with shape in them, counting in from the right (the seam). NAN for an
// empty buffer.
float topEdgeNearSeam(const uint8_t* coverage, int width, int height, int columns);

// A spring chasing a target: hz sets how quickly, damping (share of critical) how far it overshoots. It lands
// exactly on a still target, so a settled shape stays cached.
struct Spring {
    float value = 0, speed = 0;
    float step(float target, float hz, float damping, float dt);
};

/**
 * A jelly wobble: a lightly damped spring that squashes and stretches a shape after a kick.
 * The eyes have one inside FaceMotion; the mouth has its own.
 */
class Jelly {
public:
    // Starts (or adds to) a wobble, scale times the style's strength; delayMs: start this much later.
    // A new kick sets the spring's speed and damping to its style's.
    void kick(const WobbleStyle& style, unsigned long now, uint16_t delayMs = 0, float scale = 1);
    // Once per frame.
    void update(unsigned long now);
    // + = shorter and wider; exactly 0 once settled, so a still shape stays cached.
    float amount() const { return value; }
    float scaleX() const { return 1 + value * 0.7f; }
    float scaleY() const { return 1 - value; }
    // Squashes or stretches the pose about its pivot by the current amount.
    void apply(FacePose& pose) const;

private:
    float value = 0, speed = 0;
    float hz = FaceMotionConfig::wobbleHz, damping = FaceMotionConfig::wobbleDamping;
    float pending = 0;  // strength of a kick still waiting for its delay
    WobbleStyle pendingStyle;
    unsigned long pendingAt = 0, last = 0;
    bool started = false;
};

/**
 * The face's shared move, for the eyes, nose and mouth alike: shifted, rolled and scaled about the head pivot
 * (headPivotX, headPivotY), and turned (yaw: the near side wider, the far side narrower). Each feature's own pose
 * (expression, blink, wobble) rides on it: placeOnHead.
 */
struct HeadPose {
    float shiftX = 0, shiftY = 0;  // pixels, + = toward the canvas's right / down
    float lagX = 0, lagY = 0;      // pixels the face lags behind a turn / nod, times each feature's depth
    float roll = 0;                // radians, + = clockwise
    float scaleX = 1, scaleY = 1;  // about the pivot
    float yaw = 0;                 // -1..1, + = turned toward the canvas's right: the left side wider, the right narrower
    // Where a point on the left panel goes, for a feature of this depth.
    void movePoint(float& x, float& y, float depth) const;
};

// A feature's size setting: scale, about (centerX, centerY) in its own canvas, before the head moves it.
struct FeatureSize {
    float scale = 1, centerX = 0, centerY = 0;
};

// A feature's poses for its two sides (left as drawn on the left panel, right as its mirror; dx and rotate the
// same way on screen, as the display takes them) moved onto the head. The feature sits at (offsetX, offsetY) on the
// left panel. Bitmaps pass through unmoved. A turn of the feature's own (rotate) is kept but turns about the head
// pivot. size scales the feature in place first (mouth and nose: centre it on the seam so the halves still meet).
void placeOnHead(const HeadPose& head, const FacePose& left, const FacePose& right, float offsetX, float offsetY, float depth,
                 FacePose& placedLeft, FacePose& placedRight, const FeatureSize& size = {});

/**
 * Whole-face movement layered on the clips, so the face looks alive between expressions: gaze that
 * follows head tilt (shift and roll), glances it is given, a breathing stretch it is given, squash and stretch on
 * bumps, a slow drift (faceDrift), lag behind head turns and nods: all of it the head (HeadPose), shared by the
 * eyes, nose and mouth. On the eyes alone (applyEye): a small lead on glances, the stretch of looking up or down, and
 * for a boop the eyes drifting together as a hand closes in, then a jelly wobble, about the eye's pivot (the bottom
 * of the eye), so the eye stays planted on its lower edge. One for the face, updated once per frame before any
 * feature draws.
 */
class FaceMotion {
public:
    FaceMotion(float pivotX, float pivotY) : pivotX(pivotX), pivotY(pivotY) {}

    // Once per frame. A SensorData with no accelerometer (all zero) holds still.
    void update(const SensorData& sensors, unsigned long now);
    // Glance: move the gaze to x pixels (+ = toward the canvas's right) and lift (share of height, + = up) over ms,
    // on top of the tilt. glance(0, 0, ms) looks back to centre.
    void glance(float x, float lift, uint16_t ms);
    // How deep into a breath the face is (IdleRhythm::breath): 0 = at rest, 1 = the top of a sigh.
    void breathe(float amount) { breath = FaceMotionConfig::breathDepth * amount; }
    // The face's shared move this frame.
    const HeadPose& head() const { return headNow; }
    // Adds the eyes' own movement to an eye clip pose; bitmaps are left alone.
    void applyEye(FacePose& pose) const;
    // How close a hand is for a boop: 0 = none, 1 = at the closest boop distance. The eyes follow it smoothly.
    void setApproach(float closeness) { approachTarget = closeness < 0 ? 0 : closeness > 1 ? 1 : closeness; }
    // Starts (or adds to) a jelly wobble.
    void wobble(const WobbleStyle& style);

    float gazeX() const;     // pixels, + = toward the canvas's right: tilt and glances, face and eyes together
    float eyeGazeX() const;  // the eyes' own share of it
    float lift() const;      // share of height, + = taller (looking up)
    float rise() const;      // pixels the vertical gaze raises the face, + = up (the face's part, following glances)
    float roll() const { return rollNow; }        // radians the tilt rolls the face, + = clockwise
    float turn() const { return turning.value; }  // pixels the face lags behind a head turn, + = toward the canvas's right
    float nod() const { return nodding.value; }   // pixels the face lags behind a nod, + = down
    float squash() const { return squashAmount; }  // + = shorter and wider
    float approach() const { return approachNow * FaceMotionConfig::approachPx; }  // pixels inward, toward the snout
    float jelly() const { return wobbling.amount(); }  // + = shorter and wider
    float closeness() const { return approachNow; }   // the boop hand, smoothed: 0 = none, 1 = closest

    // Size settings (BLE, 1 = as drawn): each feature scales about its own centre, the mouth and nose about the seam.
    float eyeSize = 1, mouthSize = 1, noseSize = 1;

private:
    float pivotX, pivotY;
    unsigned long last = 0;
    bool started = false;

    float tiltX = 0, tiltLift = 0, rollNow = 0;  // smoothed tilt gaze and roll
    float glanceFromX = 0, glanceFromLift = 0, glanceToX = 0, glanceToLift = 0;
    unsigned long glanceStart = 0;
    uint16_t glanceMs = FaceMotionConfig::glanceMoveMs;
    float glanceX = 0, glanceLiftNow = 0;
    float breath = 0;

    float baseline = 0;  // slow-moving acceleration magnitude
    float squashAmount = 0, squashSpeed = 0;

    float approachTarget = 0, approachNow = 0;
    Jelly wobbling;
    Spring turning, nodding;
    Spring headGlanceX, headGlanceLift;  // the face following a glance: pixels, and a share of maxLift
    HeadPose headNow;

};
