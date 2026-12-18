// Clips through ClipPlayer: the rest pose, entering, holding and exiting, and what the display gets to draw.
#include <cassert>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#define PROGMEM
#include "Renderer/ClipPlayer.h"
#include "Renderer/VectorRasterizer.h"
#include "Vectors/eyes/eyeVectors.h"

static unsigned long now = 0;
unsigned long millis() { return now; }
const VectorClip* eyeSmileClipInAnotherFile();  // clip_identity.cpp

int main() {
    // One copy of each clip across files: NoseState finds the mouth's expression by its clip's address.
    assert(eyeSmileClipInAnotherFile() == &eyeSmileClip);

    // The generated clip keeps its frame timeline.
    assert(eyeSmileClip.frameCount == 128 && eyeSmileClip.loopStart == 102 && eyeSmileClip.last() == 127);
    assert(eyeNeutralClip.last() == 0);

    // A bitmap converts to a frame with no clip.
    static const uint8_t image[1] = {255};
    const FacePose still = image;
    assert(still.bitmap == image && still.shape == nullptr);

    // The player shows the rest pose, enters, holds the expression, and exits back to the rest pose.
    ClipPlayer player{eyeNeutralClip};
    FacePose f = player.update();
    assert(f.shape == &eyeNeutralClip && f.pose == 0 && f.bitmap == nullptr);
    player.play(eyeSmileClip, Motion{400, 0, 0, 0, Curve::Smooth});
    now = 200;
    f = player.update();
    assert(f.shape == &eyeSmileClip && f.pose > 0 && f.pose < 127);
    now = 500;
    f = player.update();
    assert(f.pose == 127 && !player.moving());
    player.exit();
    now = 800;
    f = player.update();
    assert(player.atNeutral() && f.shape == &eyeSmileClip && f.pose == 0);

    // Back at neutral, the clip draws exactly what the rest pose draws.
    VectorRasterizer raster;
    uint8_t a[32 * 18], b[32 * 18];
    assert(raster.render(*f.shape, f.pose, a, 32, 18));
    assert(raster.render(eyeNeutralClip, 0, b, 32, 18));
    assert(memcmp(a, b, sizeof(a)) == 0);

    // Switching clips away from neutral crossfades: the new clip starts at its neutral pose with the old shape
    // fully showing over it, and the old shape is gone after crossfadeMs.
    uint8_t smile[32 * 18], shown[32 * 18];
    raster.render(eyeSmileClip, 127, smile, 32, 18);
    player.play(eyeSmileClip, Motion{100, 0, 0, 0, Curve::Smooth});
    now = 1000;
    f = player.update();
    assert(f.pose == 127 && f.from == nullptr);
    player.play(eyeAngryClip, Motion{300, 0, 0, 0, Curve::Smooth});
    f = player.update();
    assert(f.shape == &eyeAngryClip && f.pose == 0 && f.from && f.fromWeight == 1);
    assert(player.moving() && !player.atNeutral());
    raster.render(f, shown, 32, 18);
    assert(memcmp(shown, smile, sizeof(smile)) == 0);  // nothing pops at the switch
    now = 1000 + ClipPlayer::crossfadeMs / 2;
    f = player.update();
    assert(f.fromWeight > 0 && f.fromWeight < 1);
    const uint16_t firstFade = f.fromId;

    // A switch during a fade starts from exactly what is showing, fade included.
    uint8_t before[32 * 18];
    raster.render(f, before, 32, 18);
    player.hold(eyeSadClip, 0, 100);
    f = player.update();
    assert(f.shape == &eyeSadClip && f.fromWeight == 1 && f.fromId != firstFade);
    raster.render(f, shown, 32, 18);
    for (size_t i = 0; i < sizeof(shown); ++i) assert(std::abs(shown[i] - before[i]) <= 1);
    now += 100;
    f = player.update();
    assert(f.from == nullptr && f.fromWeight == 0 && !player.moving());

    // From neutral there is nothing to fade.
    player.hold(eyeUpClip, 0);
    f = player.update();
    assert(f.from == nullptr);

    // Overshoot runs past the target and lands on it; the others stay within it.
    float peak = 0;
    for (int i = 0; i <= 100; ++i) peak = std::max(peak, ClipPlayer::ease(i / 100.0f, Curve::Overshoot));
    assert(peak > 1.05f && peak < 1.15f);
    assert(ClipPlayer::ease(0, Curve::Overshoot) == 0 && std::fabs(ClipPlayer::ease(1, Curve::Overshoot) - 1) < 1e-6);
    player.play(eyeArrowClip, Motion{400, 0, 0, 0, Curve::Smooth, Curve::Overshoot});
    float furthest = 0;
    for (int i = 0; i <= 50; ++i) {
        now += 10;
        furthest = std::max(furthest, player.update().pose);
    }
    assert(furthest > eyeArrowClip.last() && player.pose() == eyeArrowClip.last());
}
