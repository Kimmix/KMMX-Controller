// FaceMotion: gaze from tilt, idle glances, squash and stretch, and how it lands on a pose.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

#define PROGMEM
#include "Renderer/FaceMotion.h"
#include "Renderer/VectorRasterizer.h"
#include "Vectors/mouth/mouthVectors.h"

using namespace FaceMotionConfig;

static SensorData level(float x = 0, float z = 0, float magnitude = 9.81f) {
    SensorData s;
    s.accelX = x;
    s.accelY = std::sqrt(std::fmax(0.0f, magnitude * magnitude - x * x - z * z));
    s.accelZ = z;
    s.accelMagnitude = magnitude;
    return s;
}

// Runs frames of 8 ms; returns the time after the last one.
static unsigned long run(FaceMotion& motion, const SensorData& s, unsigned long from, unsigned long ms) {
    for (unsigned long t = from; t < from + ms; t += 8) motion.update(s, t);
    return from + ms;
}

// On the head: every point of a feature, on either side, lands where its own pose puts it, then moved by the head
// (shifted, lagged by depth, scaled with the side's yaw and rolled about the pivot), on screen.
static void headMove(const HeadPose& h, float depth, float side, float& x, float& y) {
    const float rx = (x - headPivotX) * h.scaleX * (1 + side * yawScale * h.yaw), ry = (y - headPivotY) * h.scaleY;
    const float c = std::cos(h.roll), s = std::sin(h.roll);
    x = headPivotX + h.shiftX + depth * h.lagX + c * rx - s * ry;
    y = headPivotY + h.shiftY + depth * h.lagY + s * rx + c * ry;
}

// Where a side's pose puts a clip point on screen, as the display draws it (the right side in its mirrored canvas).
static void onScreen(FacePose pose, float offsetX, float offsetY, float side, float& x, float& y) {
    if (side > 0) {
        pose.dx += offsetX;
    } else {
        pose.dx = offsetX - pose.dx;
        pose.rotate = -pose.rotate;
    }
    pose.dy += offsetY;
    VectorRasterizer::transformPoint(pose, x, y);
    if (side < 0) x = 2 * headPivotX - x;
}

static void onHead() {
    static const VectorClip clip = {};
    HeadPose head;
    head.shiftX = 1.3f, head.shiftY = -0.7f, head.lagX = 0.8f, head.lagY = 0.4f, head.roll = 0.07f;
    head.scaleX = 1.04f, head.scaleY = 0.97f, head.yaw = 0.5f;
    FacePose own(clip, 0);
    own.pivotX = 14, own.pivotY = 18, own.scaleX = 1.1f, own.scaleY = 0.9f, own.skewY = 0.05f, own.dx = 0.6f, own.dy = -0.3f;
    FacePose left, right;
    placeOnHead(head, own, own, 15, 0, noseDepth, left, right);
    for (float side : {1.0f, -1.0f})
        for (const float* q : {(const float[]){0, 0}, (const float[]){32, 0}, (const float[]){10, 15}, (const float[]){50, 14}}) {
            float ex = q[0], ey = q[1], ax = q[0], ay = q[1];
            onScreen(own, 15, 0, side, ex, ey);
            headMove(head, noseDepth, side, ex, ey);
            onScreen(side > 0 ? left : right, 15, 0, side, ax, ay);
            assert(std::fabs(ax - ex) < 1e-3f && std::fabs(ay - ey) < 1e-3f);
        }

    // Still on a still head: the same points as without it.
    FacePose still, stillRight;
    placeOnHead(HeadPose{}, own, own, 15, 0, eyeDepth, still, stillRight);
    float sx = 10, sy = 15, ox = 10, oy = 15;
    onScreen(still, 15, 0, 1, sx, sy);
    onScreen(own, 15, 0, 1, ox, oy);
    assert(std::fabs(sx - ox) < 1e-4f && std::fabs(sy - oy) < 1e-4f);

    // A mouth's halves (pivot on the seam) still meet there, however the head moves.
    FacePose mouth(clip, 0);
    mouth.pivotX = 50, mouth.pivotY = 7, mouth.scaleX = 1.1f, mouth.scaleY = 0.9f;
    placeOnHead(head, mouth, mouth, 14, 18, mouthDepth, left, right);
    float lx = 50, ly = 3, rx = 50, ry = 3;
    onScreen(left, 14, 18, 1, lx, ly);
    onScreen(right, 14, 18, -1, rx, ry);
    assert(std::fabs(lx - rx) < 1e-4f && std::fabs(ly - ry) < 1e-4f);

    // A size setting scales the feature on screen about its centre, on either side, before the head moves it.
    for (float side : {1.0f, -1.0f}) {
        const FeatureSize size{1.3f, 16, 9};
        placeOnHead(HeadPose{}, own, own, 15, 0, eyeDepth, left, right, size);
        float cx = size.centerX, cy = size.centerY;
        onScreen(FacePose(clip, 0), 15, 0, side, cx, cy);
        for (const float* q : {(const float[]){0, 0}, (const float[]){32, 0}, (const float[]){10, 15}}) {
            float ex = q[0], ey = q[1], ax = q[0], ay = q[1];
            onScreen(own, 15, 0, side, ex, ey);
            ex = cx + size.scale * (ex - cx), ey = cy + size.scale * (ey - cy);
            onScreen(side > 0 ? left : right, 15, 0, side, ax, ay);
            assert(std::fabs(ax - ex) < 1e-3f && std::fabs(ay - ey) < 1e-3f);
        }
    }
    // A sized mouth, centred on the seam, still meets its mirror there, whatever its own pivot.
    FacePose plain(clip, 0);
    plain.dy = 0.5f;
    placeOnHead(head, plain, plain, 14, 18, mouthDepth, left, right, {1.4f, 50, 7});
    lx = 50, ly = 3, rx = 50, ry = 3;
    onScreen(left, 14, 18, 1, lx, ly);
    onScreen(right, 14, 18, -1, rx, ry);
    assert(std::fabs(lx - rx) < 1e-4f && std::fabs(ly - ry) < 1e-4f);

    // movePoint agrees for a point on the left panel.
    float px = 20, py = 5, qx = 20, qy = 5;
    head.movePoint(px, py, mouthDepth);
    headMove(head, mouthDepth, 1, qx, qy);
    assert(px == qx && py == qy);
    std::printf("  features ride the head on both sides, and the mouth's halves stay joined\n");
}

int main() {
    // No accelerometer and not idle: the gaze stays centred and nothing squashes.
    {
        FaceMotion motion(14, 18);
        run(motion, SensorData{}, 0, 3000);
        assert(motion.gazeX() == 0 && motion.lift() == 0 && motion.squash() == 0);
    }

    // Tilt: the gaze settles at tiltGazePx times the share of gravity across the panel, both ways, and is capped.
    {
        FaceMotion motion(14, 18);
        unsigned long now = run(motion, level(9.81f * 0.5f), 0, 2000);
        assert(std::fabs(motion.gazeX() - tiltGazePx * 0.5f * tiltSignX) < 0.02f);
        now = run(motion, level(-9.81f * 0.5f), now, 2000);
        assert(std::fabs(motion.gazeX() + tiltGazePx * 0.5f * tiltSignX) < 0.02f);
        now = run(motion, level(9.81f), now, 2000);
        assert(std::fabs(std::fabs(motion.gazeX()) - maxGazePx) < 1e-6);
        now = run(motion, level(0, 9.81f * 0.5f), now, 2000);
        assert(std::fabs(motion.lift() + FaceMotionConfig::tiltLift * 0.5f * tiltSignY) < 0.002f);
        // Steady gravity never squashes.
        assert(std::fabs(motion.squash()) < 1e-3);
    }

    // Vertical gaze moves the eye: up to maxRisePx looking up, maxDropPx looking down, and onto the pose.
    {
        FaceMotion motion(14, 18);
        unsigned long now = run(motion, level(0, -9.81f * tiltSignY), 0, 2000);  // all the way up
        assert(std::fabs(motion.rise() - maxRisePx) < 1e-4f);
        now = run(motion, level(0, 9.81f * tiltSignY), now, 2000);  // all the way down
        assert(std::fabs(motion.rise() + maxDropPx) < 1e-4f);
        assert(std::fabs(motion.head().shiftY - (faceDrift(now - 8).y + maxDropPx)) < 1e-4f);
    }

    // Head turns and nods: the eyes lag against the rotation, capped, ignore gyro noise, and swing back past
    // centre when it stops, then settle exactly.
    {
        FaceMotion motion(14, 18);
        SensorData turning = level();
        turning.gyroY = 2.0f / turnSign;  // a brisk turn
        unsigned long now = run(motion, turning, 0, 1500);
        assert(std::fabs(motion.turn() + (2.0f - headDeadband) * turnPxPerRadS) < 0.02f && motion.nod() == 0);
        float past = 0;
        for (int i = 0; i < 100; ++i) {
            now = run(motion, level(), now, 8);
            past = std::fmax(past, motion.turn());
        }
        assert(past > 0.05f);  // swung back past centre
        now = run(motion, level(), now, 3000);
        assert(motion.turn() == 0);
        turning.gyroY = 50 / turnSign;
        now = run(motion, turning, now, 1500);
        assert(std::fabs(motion.turn() + maxTurnPx) < 0.02f);
        SensorData noise = level();
        noise.gyroX = noise.gyroY = headDeadband * 0.9f;
        now = run(motion, noise, now, 3000);
        assert(motion.turn() == 0 && motion.nod() == 0);
        SensorData nodding = level();
        nodding.gyroX = -1.0f / nodSign;
        now = run(motion, nodding, now, 1500);
        assert(std::fabs(motion.nod() - (1.0f - headDeadband) * nodPxPerRadS) < 0.02f);
    }

    // A jolt squashes the eye, it wobbles back, and stays within maxSquash.
    {
        FaceMotion motion(14, 18);
        unsigned long now = run(motion, level(), 0, 1000);
        now = run(motion, level(0, 0, 9.81f + 6), now, 40);
        float most = 0, least = 0;
        for (int i = 0; i < 60; ++i) {
            now = run(motion, level(), now, 8);
            most = std::fmax(most, motion.squash());
            least = std::fmin(least, motion.squash());
        }
        assert(most > 0.03f && most <= maxSquash && least < 0);  // squashed, then stretched past rest
        now = run(motion, level(), now, 1500);
        assert(std::fabs(motion.squash()) < 0.005f);
        // Noise under the deadband does nothing.
        for (int i = 0; i < 200; ++i) motion.update(level(0, 0, 9.81f + (i % 2 ? 0.3f : -0.3f)), now += 8);
        assert(std::fabs(motion.squash()) < 0.005f);
    }

    // Glances: the gaze eases to where it is told over the time given, lands exactly, and looks back to centre.
    {
        FaceMotion motion(14, 18);
        unsigned long now = run(motion, SensorData{}, 0, 100);
        motion.glance(glancePx, glanceLift, 200);
        now = run(motion, SensorData{}, now, 96);
        assert(motion.gazeX() > 0.2f * glancePx && motion.gazeX() < 0.8f * glancePx);  // part way, eased
        now = run(motion, SensorData{}, now, 120);
        assert(motion.gazeX() == glancePx && motion.lift() == glanceLift);
        // The eyes get there first; the face follows smoothly, never past the mark, and settles exactly on its share.
        assert(motion.eyeGazeX() > glancePx * (1 - glanceHeadShare) + 0.5f);
        float shift = motion.head().yaw * maxTurnPx;
        for (int i = 0; i < 200; ++i) {
            now = run(motion, SensorData{}, now, 8);
            const float h = motion.head().yaw * maxTurnPx;
            assert(h >= shift - 1e-6f && h <= glancePx * glanceHeadShare + 1e-6f && h - shift < 0.06f);  // under 0.06 px a frame
            shift = h;
        }
        assert(motion.head().yaw == glancePx * glanceHeadShare / maxTurnPx);
        assert(std::fabs(motion.eyeGazeX() - glancePx * (1 - glanceHeadShare)) < 1e-6f);
        motion.glance(0, 0, glanceMoveMs);
        now = run(motion, SensorData{}, now, 1600);
        assert(motion.gazeX() == 0 && motion.lift() == 0 && motion.head().yaw == 0 && motion.eyeGazeX() == 0);
        // The breath it is given stretches the face: none at rest, breathDepth at the top of a sigh.
        motion.breathe(1);
        now = run(motion, SensorData{}, now, 8);
        assert(std::fabs(motion.head().scaleY - (1 + breathDepth)) < 1e-5f);
        motion.breathe(0);
        run(motion, SensorData{}, now, 8);
        assert(motion.head().scaleY == 1);
    }

    // Boop: the eyes follow a closing hand inward, drift back apart, and a wobble jiggles for a while then stops.
    {
        FaceMotion motion(14, 18);
        unsigned long now = run(motion, SensorData{}, 0, 500);
        motion.setApproach(0.5f);
        now = run(motion, SensorData{}, now, 400);
        assert(std::fabs(motion.approach() - approachPx * 0.5f) < 0.01f);
        motion.setApproach(2);  // clamped to the closest distance
        now = run(motion, SensorData{}, now, 400);
        assert(std::fabs(motion.approach() - approachPx) < 0.01f);
        motion.setApproach(0);
        now = run(motion, SensorData{}, now, 80);
        assert(motion.approach() > 0.5f);  // drifts back, not a jump
        now = run(motion, SensorData{}, now, 1500);
        assert(motion.approach() < 0.01f);

        motion.wobble(WobbleStyle{});
        float first = 0, previous = 0;
        int swings = 0;
        for (int i = 0; i < 125; ++i) {  // the first second
            now = run(motion, SensorData{}, now, 8);
            if (i < 10) first = std::fmax(first, motion.jelly());
            if (i > 0 && (motion.jelly() > 0) != (previous > 0)) ++swings;
            previous = motion.jelly();
        }
        assert(first > wobbleAmount * 0.7f && first <= maxWobble);  // squashes first, by about wobbleAmount
        assert(swings >= 8);                                          // still jiggling through the first second
        now = run(motion, SensorData{}, now, 3000);
        assert(motion.jelly() == 0);  // settles to exactly still
    }

    // A delayed kick waits, then wobbles like an immediate one.
    {
        Jelly now, later;
        now.update(0);
        later.update(0);
        now.kick(WobbleStyle{}, 0);
        later.kick(WobbleStyle{}, 0, 60);
        unsigned long t = 0;
        float nowPeak = 0, laterPeak = 0;
        for (; t < 56; t += 8) {
            now.update(t);
            later.update(t);
            nowPeak = std::fmax(nowPeak, now.amount());
            assert(later.amount() == 0);
        }
        for (; t < 400; t += 8) {
            now.update(t);
            later.update(t);
            nowPeak = std::fmax(nowPeak, now.amount());
            laterPeak = std::fmax(laterPeak, later.amount());
        }
        assert(laterPeak > 0.08f && std::fabs(laterPeak - nowPeak) < 0.01f);
        FacePose pose;
        later.apply(pose);
        assert(pose.scaleY == 1 - later.amount());
    }

    // Boop speed: quicker boops wobble bigger, faster and longer; the random part varies each boop by up to 15%.
    {
        const uint32_t middle = 0x80008000u;  // both jitters at (almost) none
        const WobbleStyle jab = wobbleForBoop(50, middle), quick = wobbleForBoop(wobbleFastMs, middle);
        const WobbleStyle everyday = wobbleForBoop(400, middle), slow = wobbleForBoop(5000, middle);
        assert(std::fabs(jab.strength - quick.strength) < 1e-6);  // faster than wobbleFastMs is all the same
        assert(std::fabs(quick.strength - 1) < 0.01f && std::fabs(quick.hz - wobbleMaxHz) < 0.05f);
        assert(std::fabs(slow.strength - wobbleMinStrength) < 0.01f && std::fabs(slow.hz - wobbleMinHz) < 0.05f);
        assert(everyday.strength > 0.6f && everyday.strength < 0.8f);  // 400 ms lands near the middle
        assert(wobbleForBoop(200, middle).strength > wobbleForBoop(300, middle).strength);

        // Time until the swing stays under 5% of its first peak: about wobbleMaxSec for a jab, wobbleMinSec slow.
        auto ringSeconds = [](const WobbleStyle& style) {
            Jelly jelly;
            jelly.update(0);
            jelly.kick(style, 0);
            float peak = 0;
            unsigned long quiet = 0;
            for (unsigned long t = 0; t < 5000; t += 4) {
                jelly.update(t);
                peak = std::fmax(peak, jelly.amount());
                if (std::fabs(jelly.amount()) > 0.05f * peak) quiet = t;
            }
            return quiet / 1000.0f;
        };
        assert(std::fabs(ringSeconds(quick) - wobbleMaxSec) < 0.35f);
        assert(std::fabs(ringSeconds(slow) - wobbleMinSec) < 0.25f);

        float lo = 10, hi = 0;
        for (uint32_t r = 1; r < 2000; ++r) {
            const float s = wobbleForBoop(400, r * 2654435761u).strength / everyday.strength;
            lo = std::fmin(lo, s);
            hi = std::fmax(hi, s);
        }
        assert(lo >= 1 - wobbleJitter - 1e-4f && hi <= 1 + wobbleJitter + 1e-4f && hi - lo > wobbleJitter);
    }

    // Face drift: within its range, smooth from frame to frame, really wandering, and the same at the same time.
    {
        float loX = 1, hiX = -1, loY = 1, hiY = -1;
        Drift previous = faceDrift(0);
        for (unsigned long t = 8; t < 60000; t += 8) {
            const Drift d = faceDrift(t);
            assert(std::fabs(d.x) <= driftPxX + 1e-6f && std::fabs(d.y) <= driftPxY + 1e-6f);
            assert(std::fabs(d.x - previous.x) < 0.02f * driftPxX && std::fabs(d.y - previous.y) < 0.03f * driftPxY);
            loX = std::fmin(loX, d.x); hiX = std::fmax(hiX, d.x);
            loY = std::fmin(loY, d.y); hiY = std::fmax(hiY, d.y);
            previous = d;
        }
        assert(hiX - loX > driftPxX && hiY - loY > driftPxY);
        assert(faceDrift(12345).x == faceDrift(12345).x);

        // The face carries it on top of its gaze.
        FaceMotion motion(14, 18);
        run(motion, SensorData{}, 0, 5000);
        const Drift d = faceDrift(4992);
        assert(std::fabs(motion.head().shiftX - (motion.gazeX() + d.x)) < 1e-6f && std::fabs(motion.head().shiftY - d.y) < 1e-6f);
    }

    // Tilt moves and rolls the head; on an eye pose: bitmaps untouched, clip poses get the eye's pivot and approach.
    {
        FaceMotion motion(14, 18);
        run(motion, level(9.81f * 0.5f), 0, 2000);
        assert(std::fabs(motion.head().shiftX - faceDrift(1992).x - tiltGazePx * 0.5f * tiltSignX) < 0.02f);
        assert(std::fabs(motion.roll() + rollSign * maxRollRad * 0.5f) < 0.002f && motion.head().roll == motion.roll());
        static const uint8_t image[1] = {255};
        FacePose bitmap = image;
        motion.applyEye(bitmap);
        assert(!bitmap.moved() && bitmap.pivotX == 0);
        static const VectorClip clip = {};
        FacePose pose(clip, 3);
        motion.applyEye(pose);
        assert(pose.pivotX == 14 && pose.pivotY == 18 && pose.mirroredDx == 0 && pose.dx == 0);
        motion.setApproach(1);
        run(motion, level(9.81f * 0.5f), 2000, 500);
        FacePose near(clip, 3);
        motion.applyEye(near);
        assert(std::fabs(near.mirroredDx - approachPx) < 0.01f);
    }

    onHead();

    // The nose's reading of the mouth: a straight edge reads back to the sub-pixel, wherever it sits in its row.
    {
        uint8_t buffer[10 * 8] = {};
        for (const float edge : {3.0f, 3.4f, 3.7f, 0.2f}) {
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 10; ++x) {
                    const float cover = std::fmin(1.0f, std::fmax(0.0f, y + 1 - edge));
                    buffer[y * 10 + x] = x >= 4 ? uint8_t(cover * 255 + 0.5f) : 0;
                }
            assert(std::fabs(topEdgeNearSeam(buffer, 10, 8, 3) - edge) < 0.01f);
            // Empty columns at the seam are skipped: it reads the first columns in from the seam that have shape.
            for (int y = 0; y < 8; ++y) buffer[y * 10 + 9] = buffer[y * 10 + 8] = 0;
            assert(std::fabs(topEdgeNearSeam(buffer, 10, 8, 3) - edge) < 0.01f);
        }
        const uint8_t empty[4 * 4] = {};
        assert(std::isnan(topEdgeNearSeam(empty, 4, 4, 2)));
    }

    // On the real mouths (50 x 14): opening wide raises the edge well above neutral, a small one lowers it.
    {
        static VectorRasterizer raster;
        static uint8_t mouth[50 * 14];
        auto top = [&](const VectorClip& clip) {
            const bool drawn = raster.render(clip, clip.last(), mouth, 50, 14);
            assert(drawn);
            return topEdgeNearSeam(mouth, 50, 14, noseFollowColumns);
        };
        const float rest = top(mouthNeutralClip);
        assert(top(mouthAHClip) < rest - 3 && top(mouthShockClip) < rest - 3);
        assert(top(mouthSmallClip) > rest);
        // AH opens far enough to push the nose its whole way up.
        assert((top(mouthAHClip) - rest) * noseFollow < -maxNoseShiftPx);
    }
    // The nose's spring: pops about a quarter past a step, then lands exactly on it and stops.
    {
        Spring spring;
        float peak = 0;
        int frames = 0;
        for (; frames < 500 && !(spring.value == 1 && spring.speed == 0); ++frames)
            peak = std::fmax(peak, spring.step(1, noseSpringHz, noseSpringDamping, 0.008f));
        assert(peak > 1.15f && peak < 1.35f);
        assert(spring.value == 1 && frames * 8 < 1500);
    }
    std::printf("  tilt gaze, glances, squash, breathing, boop approach, wobble, the nose's mouth reading and spring behave\n");
}
