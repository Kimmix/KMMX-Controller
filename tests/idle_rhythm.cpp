// IdleRhythm: one breath, and looks, blinks, winks and hints tied to it.
#include <cassert>
#include <cmath>
#include <cstdio>

#include "Renderer/IdleRhythm.h"

using namespace IdleRhythmConfig;
using Phase = IdleRhythm::Phase;

static bool isHint(IdleLook l) { return l >= IdleLook::Smile; }

int main() {
    // Awake and idle for ten minutes, frames of 8 ms.
    {
        IdleRhythm r;
        r.seed(12345);
        float previous = 0, deepest = 0, previousLid = 0;
        int breaths = 0, sighs = 0, blinks = 0, winks = 0, looks = 0, hints = 0, sideLooks = 0;
        uint16_t blinkId = r.blinkId(), lookId = r.look().id;
        Phase phase = r.phase();
        unsigned long lastHintAt = 0;
        bool hintSeen = false;
        for (unsigned long t = 0; t < 600000; t += 8) {
            r.update(t, false, true);
            const float b = r.breath();
            assert(b >= 0 && b <= 1.0001f);
            assert(std::fabs(b - previous) < 0.03f);  // smooth: no jumps between frames
            previous = b;
            deepest = std::fmax(deepest, b);
            if (r.phase() != phase) {
                if (r.phase() == Phase::Inhale) ++breaths;
                phase = r.phase();
            }
            if (r.sighLid() > 0) assert(r.phase() == Phase::Exhale);
            if (r.sighLid() > 0.99f && previousLid <= 0.99f) ++sighs;
            previousLid = r.sighLid();
            if (r.blinkId() != blinkId) {
                blinkId = r.blinkId();
                ++blinks;
                // Never through a sigh's exhale; a wink only looking ahead, at an exhale's start or between breaths.
                if (r.wink()) {
                    ++winks;
                    assert(r.phase() != Phase::Inhale && r.phase() != Phase::Hold && r.look().look == IdleLook::Centre);
                }
                assert(r.sighLid() == 0);
            }
            if (r.look().id != lookId) {
                lookId = r.look().id;
                ++looks;
                const IdleLook l = r.look().look;
                if (l == IdleLook::Side) {
                    ++sideLooks;
                    assert(std::fabs(r.look().x) >= 0.4f && std::fabs(r.look().x) <= 1 && std::fabs(r.look().y) <= 0.35f);
                }
                if (isHint(l)) {
                    // Hints come between breaths, with the breath held at rest, and far enough apart.
                    ++hints;
                    assert(r.phase() == Phase::Rest && b == 0);
                    assert(!hintSeen || t - lastHintAt >= hintGapMs);
                    lastHintAt = t;
                    hintSeen = true;
                }
            }
            if (isHint(r.look().look)) assert(r.breath() == 0);  // the breath waits while the face hints
        }
        std::printf("  10 min: %d breaths, %d sighs, %d blinks (%d winks), %d looks (%d sideways), %d hints\n", breaths,
                    sighs, blinks, winks, looks, sideLooks, hints);
        assert(breaths > 100 && breaths < 200);         // about 4-5 s each
        assert(sighs >= 5 && sighs <= breaths / 9);     // every 10-20 breaths
        assert(std::fabs(deepest - 1) < 0.01f);         // a sigh reaches the top
        assert(blinks > 60 && blinks < 250 && winks > 0);
        assert(looks > 150 && hints >= 5 && hints <= 40);
    }

    // Asleep: slow breaths, no looks or blinks; eyes busy: back to centre, no blinks, the breath goes on.
    {
        IdleRhythm r;
        r.seed(7);
        int breaths = 0;
        Phase phase = r.phase();
        const uint16_t blinks = r.blinkId();
        for (unsigned long t = 0; t < 120000; t += 8) {
            r.update(t, true, false);
            if (r.phase() != phase && (phase = r.phase()) == Phase::Inhale) ++breaths;
        }
        assert(breaths > 8 && breaths < 20 && r.blinkId() == blinks && r.look().look == IdleLook::Centre);

        IdleRhythm busy;
        busy.seed(9);
        unsigned long t = 0;
        for (; t < 60000; t += 8) busy.update(t, false, true);
        const uint16_t before = busy.blinkId();
        float moved = 0;
        for (; t < 90000; t += 8) {
            busy.update(t, false, false);
            moved = std::fmax(moved, busy.breath());
            assert(busy.look().look == IdleLook::Centre);
        }
        assert(busy.blinkId() == before && moved > 0.8f);
    }

    // The same seed plays the same idle.
    {
        IdleRhythm a, b;
        a.seed(42);
        b.seed(42);
        for (unsigned long t = 0; t < 60000; t += 8) {
            a.update(t, false, true);
            b.update(t, false, true);
            assert(a.breath() == b.breath() && a.look().id == b.look().id && a.blinkId() == b.blinkId());
        }
    }
    std::printf("  breath, looks, blinks, winks and hints keep in step\n");
}
