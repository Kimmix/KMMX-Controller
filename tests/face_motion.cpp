// FaceMotion: gaze from tilt, idle glances, squash and stretch, and how it lands on a pose.
#include <cassert>
#include <cmath>
#include <cstdio>

#include "Renderer/FaceMotion.h"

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
static unsigned long run(FaceMotion& motion, const SensorData& s, bool idle, unsigned long from, unsigned long ms) {
    for (unsigned long t = from; t < from + ms; t += 8) motion.update(s, idle, t);
    return from + ms;
}

int main() {
    // No accelerometer and not idle: the gaze stays centred and nothing squashes.
    {
        FaceMotion motion(14, 18);
        run(motion, SensorData{}, false, 0, 3000);
        assert(motion.gazeX() == 0 && motion.lift() == 0 && motion.squash() == 0);
    }

    // Tilt: the gaze settles at tiltGazePx times the share of gravity across the panel, both ways, and is capped.
    {
        FaceMotion motion(14, 18);
        unsigned long now = run(motion, level(9.81f * 0.5f), false, 0, 2000);
        assert(std::fabs(motion.gazeX() - tiltGazePx * 0.5f * tiltSignX) < 0.02f);
        now = run(motion, level(-9.81f * 0.5f), false, now, 2000);
        assert(std::fabs(motion.gazeX() + tiltGazePx * 0.5f * tiltSignX) < 0.02f);
        now = run(motion, level(9.81f), false, now, 2000);
        assert(std::fabs(std::fabs(motion.gazeX()) - maxGazePx) < 1e-6);
        now = run(motion, level(0, 9.81f * 0.5f), false, now, 2000);
        assert(std::fabs(motion.lift() + FaceMotionConfig::tiltLift * 0.5f * tiltSignY) < 0.002f);
        // Steady gravity never squashes.
        assert(std::fabs(motion.squash()) < 1e-3);
    }

    // A jolt squashes the eye, it wobbles back, and stays within maxSquash.
    {
        FaceMotion motion(14, 18);
        unsigned long now = run(motion, level(), false, 0, 1000);
        now = run(motion, level(0, 0, 9.81f + 6), false, now, 40);
        float most = 0, least = 0;
        for (int i = 0; i < 60; ++i) {
            now = run(motion, level(), false, now, 8);
            most = std::fmax(most, motion.squash());
            least = std::fmin(least, motion.squash());
        }
        assert(most > 0.03f && most <= maxSquash && least < 0);  // squashed, then stretched past rest
        now = run(motion, level(), false, now, 1500);
        assert(std::fabs(motion.squash()) < 0.005f);
        // Noise under the deadband does nothing.
        for (int i = 0; i < 200; ++i) motion.update(level(0, 0, 9.81f + (i % 2 ? 0.3f : -0.3f)), false, now += 8);
        assert(std::fabs(motion.squash()) < 0.005f);
    }

    // Idle glances: small, they happen, and they return to centre once no longer idle.
    {
        FaceMotion motion(14, 18);
        motion.seed(12345);
        float furthest = 0;
        unsigned long now = 0;
        for (; now < 30000; now += 8) {
            motion.update(SensorData{}, true, now);
            furthest = std::fmax(furthest, std::fabs(motion.gazeX()));
            assert(std::fabs(motion.gazeX()) <= glancePx && std::fabs(motion.lift()) <= glanceLift);
        }
        assert(furthest > 0.2f);
        run(motion, SensorData{}, false, now, glanceMoveMs + 16);
        assert(motion.gazeX() == 0 && motion.lift() == 0);
    }

    // On a pose: bitmaps untouched; clip poses move and scale about the pivot.
    {
        FaceMotion motion(14, 18);
        run(motion, level(9.81f * 0.5f), false, 0, 2000);
        static const uint8_t image[1] = {255};
        FacePose bitmap = image;
        motion.apply(bitmap);
        assert(!bitmap.moved() && bitmap.pivotX == 0);
        static const VectorClip clip = {};
        FacePose pose(clip, 3);
        motion.apply(pose);
        assert(pose.pivotX == 14 && pose.pivotY == 18 && pose.dx == motion.gazeX() && pose.moved());
        assert(std::fabs(pose.scaleY - 1) <= breathDepth + 0.001f);
    }
    std::printf("  tilt gaze, glances, squash and breathing behave\n");
}
