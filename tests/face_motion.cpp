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
        static const VectorClip clip = {};
        FacePose pose(clip, 0);
        motion.apply(pose);
        assert(std::fabs(pose.dy - (faceDrift(now - 8).y + maxDropPx)) < 1e-4f);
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
        motion.glance(0, 0, glanceMoveMs);
        run(motion, SensorData{}, now, glanceMoveMs + 16);
        assert(motion.gazeX() == 0 && motion.lift() == 0);
        // The breath it is given stretches the eye: none at rest, breathDepth at the top of a sigh.
        static const VectorClip clip = {};
        motion.breathe(1);
        FacePose top(clip, 0);
        motion.apply(top);
        assert(std::fabs(top.scaleY - (1 + breathDepth)) < 1e-5f);
        motion.breathe(0);
        FacePose rest(clip, 0);
        motion.apply(rest);
        assert(rest.scaleY == 1);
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

        // The eyes carry it on top of their gaze.
        FaceMotion motion(14, 18);
        run(motion, SensorData{}, 0, 5000);
        static const VectorClip clip = {};
        FacePose pose(clip, 0);
        motion.apply(pose);
        const Drift d = faceDrift(4992);
        assert(std::fabs(pose.dx - (motion.gazeX() + d.x)) < 1e-6f && std::fabs(pose.dy - d.y) < 1e-6f);
    }

    // On a pose: bitmaps untouched; clip poses move and scale about the pivot.
    {
        FaceMotion motion(14, 18);
        run(motion, level(9.81f * 0.5f), 0, 2000);
        static const uint8_t image[1] = {255};
        FacePose bitmap = image;
        motion.apply(bitmap);
        assert(!bitmap.moved() && bitmap.pivotX == 0);
        static const VectorClip clip = {};
        FacePose pose(clip, 3);
        motion.apply(pose);
        assert(pose.pivotX == 14 && pose.pivotY == 18 && pose.moved());
        assert(pose.mirroredDx == 0);
        motion.setApproach(1);
        run(motion, level(9.81f * 0.5f), 2000, 500);
        FacePose near(clip, 3);
        motion.apply(near);
        assert(std::fabs(near.mirroredDx - approachPx) < 0.01f);
        assert(std::fabs(pose.scaleY - 1) <= breathDepth + 0.001f);
    }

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
