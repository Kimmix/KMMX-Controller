#include "FaceMotion.h"
#include <math.h>

using namespace FaceMotionConfig;

namespace {
constexpr float gravity = 9.81f;
constexpr float twoPi = 6.2831853f;

float clampf(float value, float lo, float hi) { return value < lo ? lo : value > hi ? hi : value; }
}  // namespace

void FaceMotion::update(const SensorData& sensors, unsigned long now) {
    const float dt = started ? clampf((now - last) / 1000.0f, 0, 0.05f) : 0;
    last = now;
    const bool sensing = sensors.accelMagnitude > 0 && isfinite(sensors.accelMagnitude) &&
                         isfinite(sensors.accelX) && isfinite(sensors.accelZ);
    if (!started) {
        started = true;
        baseline = sensing ? sensors.accelMagnitude : gravity;
    }

    // Gaze follows tilt: the share of gravity across each panel axis, smoothed.
    const float wantX = sensing ? clampf(tiltSignX * sensors.accelX / gravity, -1, 1) * tiltGazePx : 0;
    const float wantLift = sensing ? -clampf(tiltSignY * sensors.accelZ / gravity, -1, 1) * FaceMotionConfig::tiltLift : 0;
    const float wantRoll = sensing ? -rollSign * clampf(sensors.accelX / gravity, -1, 1) * maxRollRad : 0;
    const float follow = dt > 0 ? 1 - expf(-dt / gazeFollowSec) : 0;
    tiltX += (wantX - tiltX) * follow;
    tiltLift += (wantLift - tiltLift) * follow;
    rollNow += (wantRoll - rollNow) * follow;

    // Glances: ease toward the one asked for.
    const float t = clampf(float(now - glanceStart) / (glanceMs ? glanceMs : 1), 0, 1);
    const float eased = t * t * (3 - 2 * t);
    glanceX = glanceFromX + (glanceToX - glanceFromX) * eased;
    glanceLiftNow = glanceFromLift + (glanceToLift - glanceFromLift) * eased;
    headGlanceX.step(glanceX * glanceHeadShare, headFollowHz, 1, dt);
    headGlanceLift.step(glanceLiftNow / maxLift, headFollowHz, 1, dt);

    // Squash: a damped spring toward the squash a sudden acceleration asks for (harder push = shorter eye).
    float push = 0;
    if (sensing) {
        baseline += (sensors.accelMagnitude - baseline) * (dt > 0 ? 1 - expf(-dt / squashBaselineSec) : 0);
        const float jolt = sensors.accelMagnitude - baseline;
        if (fabsf(jolt) > squashDeadband) push = (jolt - copysignf(squashDeadband, jolt)) * squashPerMs2;
    }
    const float omega = twoPi * squashHz;
    squashSpeed += (omega * omega * (clampf(push, -maxSquash, maxSquash) - squashAmount) -
                    2 * squashDamping * omega * squashSpeed) * dt;
    squashAmount = clampf(squashAmount + squashSpeed * dt, -maxSquash, maxSquash);

    // Head turns and nods: the eyes lag against the rotation, on a spring.
    const auto lag = [&](float rate, float pxPerRadS, float limit) {
        if (!isfinite(rate) || fabsf(rate) <= headDeadband) return 0.0f;
        return clampf(-(rate - copysignf(headDeadband, rate)) * pxPerRadS, -limit, limit);
    };
    turning.step(lag(turnSign * sensors.gyroY, turnPxPerRadS, maxTurnPx), headSpringHz, headSpringDamping, dt);
    nodding.step(lag(nodSign * sensors.gyroX, nodPxPerRadS, maxNodPx), headSpringHz, headSpringDamping, dt);

    // Boop: follow the hand in quickly, drift back apart more slowly.
    const float approachTau = approachTarget > approachNow ? approachSec : approachReturnSec;
    approachNow += (approachTarget - approachNow) * (dt > 0 ? 1 - expf(-dt / approachTau) : 0);
    wobbling.update(now);

    // The head: everything above but the eyes' own share
    const Drift drift = faceDrift(now);
    headNow.shiftX = clampf(tiltX + headGlanceX.value, -maxGazePx, maxGazePx) + drift.x;
    headNow.shiftY = drift.y - rise();
    headNow.lagX = turning.value;
    headNow.lagY = nodding.value;
    headNow.roll = rollNow;
    headNow.scaleX = 1 + squashAmount * 0.5f;
    headNow.scaleY = (1 + breath) * (1 - squashAmount);
    headNow.yaw = clampf((turning.value + headGlanceX.value) / maxTurnPx, -1, 1);
}

void FaceMotion::wobble(const WobbleStyle& style) { wobbling.kick(style, last); }

void FaceMotion::glance(float x, float lift, uint16_t ms) {
    glanceFromX = glanceX;
    glanceFromLift = glanceLiftNow;
    glanceToX = x;
    glanceToLift = lift;
    glanceStart = last;
    glanceMs = ms;
}

Drift faceDrift(unsigned long now) {
    auto wave = [now](uint16_t periodMs) { return sinf(twoPi * float(now % periodMs) / periodMs); };
    return {driftPxX * (0.6f * wave(driftXSlowMs) + 0.4f * wave(driftXFastMs)),
            driftPxY * (0.6f * wave(driftYSlowMs) + 0.4f * wave(driftYFastMs))};
}

WobbleStyle wobbleForBoop(unsigned long approachMs, uint32_t random) {
    // energy: 1 for the quickest boops, 0 for the slowest, curved so everyday boops spread across the range
    const float ms = clampf(float(approachMs), wobbleFastMs, wobbleSlowMs);
    const float energy = powf(1 - (ms - wobbleFastMs) / (wobbleSlowMs - wobbleFastMs), wobbleCurve);
    const float jitterSize = 1 + wobbleJitter * ((random & 0xFFFF) / 32767.5f - 1);
    const float jitterHz = 1 + wobbleJitter * ((random >> 16) / 32767.5f - 1);

    WobbleStyle style;
    style.strength = (wobbleMinStrength + (1 - wobbleMinStrength) * energy) * jitterSize;
    style.hz = (wobbleMinHz + (wobbleMaxHz - wobbleMinHz) * energy) * jitterHz;
    // The swing dies down as exp(-damping * omega * t): about 5% after 3 / (damping * omega) seconds.
    const float seconds = wobbleMinSec + (wobbleMaxSec - wobbleMinSec) * energy;
    style.damping = 3 / (seconds * twoPi * style.hz);
    return style;
}

float Spring::step(float target, float hz, float damping, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    const float omega = twoPi * hz;
    speed += (-omega * omega * (value - target) - 2 * damping * omega * speed) * dt;
    value += speed * dt;
    if (fabsf(value - target) < 0.005f && fabsf(speed) < 0.05f) {
        value = target;
        speed = 0;
    }
    return value;
}

void Jelly::kick(const WobbleStyle& style, unsigned long now, uint16_t delayMs, float scale) {
    pending += style.strength * scale;
    pendingStyle = style;
    pendingAt = now + delayMs;
}

void Jelly::update(unsigned long now) {
    const float dt = started ? clampf((now - last) / 1000.0f, 0, 0.05f) : 0;
    started = true;
    last = now;
    if (pending != 0 && (long)(now - pendingAt) >= 0) {
        // A kick in speed: the first swing reaches about wobbleAmount * strength, squashing first (like a poke).
        hz = pendingStyle.hz;
        damping = pendingStyle.damping;
        speed += pending * wobbleAmount * twoPi * hz;
        pending = 0;
    }
    if (value == 0 && speed == 0) return;
    const float omega = twoPi * hz;
    speed += (-omega * omega * value - 2 * damping * omega * speed) * dt;
    value = clampf(value + speed * dt, -maxWobble, maxWobble);
    if (fabsf(value) < 0.0005f && fabsf(speed) < 0.02f) value = speed = 0;  // settled
}

void Jelly::apply(FacePose& pose) const {
    pose.scaleY *= scaleY();
    pose.scaleX *= scaleX();
}

float topEdgeNearSeam(const uint8_t* coverage, int width, int height, int columns) {
    float sum = 0;
    int found = 0;
    for (int x = width - 1; x >= 0 && found < columns; --x) {
        // The first solid-ish pixel, then the edge inside it or the one above from their partial coverage:
        // an edge at y = 3.4 leaves row 3 at 60% and row 4 full; one at 3.7 leaves row 3 at 30%.
        for (int y = 0; y < height; ++y) {
            const int c = coverage[y * width + x];
            if (c < 128) continue;
            const float above = y > 0 ? coverage[(y - 1) * width + x] / 255.0f : 0;
            sum += y + 1 - c / 255.0f - above;
            ++found;
            break;
        }
    }
    return found ? sum / found : NAN;
}

float FaceMotion::gazeX() const { return clampf(tiltX + glanceX, -maxGazePx, maxGazePx); }

float FaceMotion::eyeGazeX() const { return clampf(glanceX - headGlanceX.value, -eyeGazePx, eyeGazePx); }

float FaceMotion::lift() const { return clampf(tiltLift + glanceLiftNow, -maxLift, maxLift); }

float FaceMotion::rise() const {
    const float share = clampf(tiltLift / maxLift + headGlanceLift.value, -1, 1);
    return share * (share > 0 ? maxRisePx : maxDropPx);
}

void FaceMotion::applyEye(FacePose& pose) const {
    if (!pose.shape) return;
    pose.pivotX = pivotX;
    pose.pivotY = pivotY;
    pose.dx += eyeGazeX();
    pose.mirroredDx += approach();
    pose.scaleY *= 1 + lift();
    wobbling.apply(pose);
}

void HeadPose::movePoint(float& x, float& y, float depth) const {
    const float sx = scaleX * (1 + yawScale * yaw * (x < headPivotX ? 1 : -1));
    const float rx = (x - headPivotX) * sx, ry = (y - headPivotY) * scaleY;
    const float c = cosf(roll), s = sinf(roll);
    x = headPivotX + shiftX + depth * lagX + c * rx - s * ry;
    y = headPivotY + shiftY + depth * lagY + s * rx + c * ry;
}

namespace {
// One side in its own canvas (side 1: the left panel; -1: the mirror's canvas, where screen x runs backwards). The
// pose's own transform (scale about its pivot, skew, move) is re-expressed about the head pivot, then the head's
// scale and roll wrap it and its shift moves it: one affine transform, so the shape stays one clean raster.
FacePose onHead(const HeadPose& head, const FacePose& own, float offsetX, float offsetY, float depth, float side,
                const FeatureSize& size) {
    if (!own.shape) return own;
    // The size first, folded into the pose's own transform: scaled by k about the centre after it (dx is on screen,
    // so backwards in the mirror's canvas)
    const float k = size.scale;
    FacePose pose = own;
    pose.scaleX *= k;
    pose.scaleY *= k;
    pose.skewY *= k;
    pose.dx = k * own.dx + side * (k - 1) * (own.pivotX - size.centerX);
    pose.dy = k * own.dy + (k - 1) * (own.pivotY - size.centerY);
    const float px = headPivotX - offsetX, py = headPivotY - offsetY;  // the head pivot in the feature's canvas
    const float hx = head.scaleX * (1 + side * yawScale * head.yaw), hy = head.scaleY;
    const float roll = side * head.roll;
    const float c = cosf(roll), s = sinf(roll);
    // Where the pose's own transform puts the head pivot, relative to it (scale and skew about the pose's pivot,
    // then its move; dx is on screen, so backwards in the mirror's canvas)
    const float ax = (px - pose.pivotX) * pose.scaleX, ay = (py - pose.pivotY) * pose.scaleY + pose.skewY * (px - pose.pivotX);
    const float vx = hx * (ax + pose.pivotX - px + side * pose.dx), vy = hy * (ay + pose.pivotY - py + pose.dy);
    FacePose placed = pose;
    placed.pivotX = px;
    placed.pivotY = py;
    placed.scaleX = hx * pose.scaleX;
    placed.scaleY = hy * pose.scaleY;
    placed.skewY = hy * pose.skewY;
    const float dx = side * (head.shiftX + depth * head.lagX) + c * vx - s * vy;
    placed.dy = head.shiftY + depth * head.lagY + s * vx + c * vy;
    // Back to the display's terms: dx and rotate the same way on screen for both sides
    placed.dx = side * dx;
    placed.rotate = head.roll + pose.rotate;
    return placed;
}
}  // namespace

void placeOnHead(const HeadPose& head, const FacePose& left, const FacePose& right, float offsetX, float offsetY, float depth,
                 FacePose& placedLeft, FacePose& placedRight, const FeatureSize& size) {
    placedLeft = onHead(head, left, offsetX, offsetY, depth, 1, size);
    placedRight = onHead(head, right, offsetX, offsetY, depth, -1, size);
}
