#include "FaceMotion.h"
#include <math.h>

using namespace FaceMotionConfig;

namespace {
constexpr float gravity = 9.81f;
constexpr float twoPi = 6.2831853f;

float clampf(float value, float lo, float hi) { return value < lo ? lo : value > hi ? hi : value; }
}  // namespace

uint32_t FaceMotion::next() {
    // xorshift32: plenty for picking glance timing and direction
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    return random;
}

void FaceMotion::update(const SensorData& sensors, bool idle, unsigned long now) {
    const float dt = started ? clampf((now - last) / 1000.0f, 0, 0.05f) : 0;
    last = now;
    const bool sensing = sensors.accelMagnitude > 0 && isfinite(sensors.accelMagnitude) &&
                         isfinite(sensors.accelX) && isfinite(sensors.accelZ);
    if (!started) {
        started = true;
        baseline = sensing ? sensors.accelMagnitude : gravity;
        nextGlance = now + glanceMinMs;
    }

    // Gaze follows tilt: the share of gravity across each panel axis, smoothed.
    const float wantX = sensing ? clampf(tiltSignX * sensors.accelX / gravity, -1, 1) * tiltGazePx : 0;
    const float wantLift = sensing ? -clampf(tiltSignY * sensors.accelZ / gravity, -1, 1) * FaceMotionConfig::tiltLift : 0;
    const float follow = dt > 0 ? 1 - expf(-dt / gazeFollowSec) : 0;
    tiltX += (wantX - tiltX) * follow;
    tiltLift += (wantLift - tiltLift) * follow;

    // Glances: while idle, a quick move every few seconds; otherwise back to centre.
    if ((long)(now - nextGlance) >= 0 || (!idle && (glanceToX != 0 || glanceToLift != 0))) {
        glanceFromX = glanceX;
        glanceFromLift = glanceLiftNow;
        const bool centre = !idle || next() % 2 == 0;
        glanceToX = centre ? 0 : uniform(-glancePx, glancePx);
        glanceToLift = centre ? 0 : uniform(-glanceLift, glanceLift);
        glanceStart = now;
        nextGlance = now + glanceMinMs + next() % (glanceMaxMs - glanceMinMs);
    }
    const float t = clampf(float(now - glanceStart) / glanceMoveMs, 0, 1);
    const float eased = t * t * (3 - 2 * t);
    glanceX = glanceFromX + (glanceToX - glanceFromX) * eased;
    glanceLiftNow = glanceFromLift + (glanceToLift - glanceFromLift) * eased;

    breath = breathDepth * sinf(twoPi * float(now % breathMs) / breathMs);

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

    // Boop: follow the hand in quickly, drift back apart more slowly.
    const float approachTau = approachTarget > approachNow ? approachSec : approachReturnSec;
    approachNow += (approachTarget - approachNow) * (dt > 0 ? 1 - expf(-dt / approachTau) : 0);
    wobbling.update(now);
}

void FaceMotion::wobble(float strength) { wobbling.kick(strength, last); }

void Jelly::kick(float strength, unsigned long now, uint16_t delayMs) {
    pending += strength;
    pendingAt = now + delayMs;
}

void Jelly::update(unsigned long now) {
    const float dt = started ? clampf((now - last) / 1000.0f, 0, 0.05f) : 0;
    started = true;
    last = now;
    if (pending != 0 && (long)(now - pendingAt) >= 0) {
        // A kick in speed: the first swing reaches about wobbleAmount * strength, squashing first (like a poke).
        speed += pending * wobbleAmount * twoPi * wobbleHz;
        pending = 0;
    }
    if (value == 0 && speed == 0) return;
    const float omega = twoPi * wobbleHz;
    speed += (-omega * omega * value - 2 * wobbleDamping * omega * speed) * dt;
    value = clampf(value + speed * dt, -maxWobble, maxWobble);
    if (fabsf(value) < 0.0005f && fabsf(speed) < 0.02f) value = speed = 0;  // settled
}

void Jelly::apply(FacePose& pose) const {
    pose.scaleY *= 1 - value;
    pose.scaleX *= 1 + value * 0.7f;
}

float FaceMotion::gazeX() const { return clampf(tiltX + glanceX, -maxGazePx, maxGazePx); }

float FaceMotion::lift() const { return clampf(tiltLift + glanceLiftNow, -maxLift, maxLift); }

void FaceMotion::apply(FacePose& pose) const {
    if (!pose.shape) return;
    pose.pivotX = pivotX;
    pose.pivotY = pivotY;
    pose.dx += gazeX();
    pose.mirroredDx += approach();
    pose.scaleY *= (1 + lift() + breath) * (1 - squashAmount);
    pose.scaleX *= 1 + squashAmount * 0.5f;
    wobbling.apply(pose);
}
