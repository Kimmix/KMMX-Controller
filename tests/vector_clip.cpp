// Vector clips through Clip and ClipPlayer: the timeline, the rest pose, and what the display gets to rasterize.
#include <cassert>
#include <cstring>

#define PROGMEM
#include "Renderer/ClipPlayer.h"
#include "Renderer/VectorRasterizer.h"
#include "Vectors/eyes/eyeVectors.h"

static unsigned long now = 0;
unsigned long millis() { return now; }

int main() {
    const Clip smile = Clip::of(eyeSmileVClip);
    const Clip rest = Clip::of(eyeNeutralClip);

    // Same timeline as the bitmap strip; poses clamp to it and carry no bitmaps.
    assert(smile.frameCount == 128 && smile.loopStart == 102 && smile.last() == 127);
    assert(smile.at(-4).shape == &eyeSmileVClip && smile.at(-4).pose == 0);
    assert(smile.at(50.5f).pose == 50.5f && smile.at(50.5f).a == nullptr && smile.at(50.5f).nearest() == nullptr);
    assert(smile.at(500).pose == 127);
    assert(rest.last() == 0 && rest.at(3).pose == 0);

    // A bitmap clip still blends two frames.
    static const uint8_t f0[1] = {0}, f1[1] = {255};
    static const uint8_t* const frames[] = {f0, f1};
    const Clip strip = {frames, 2, 0};
    const AnimFrame half = strip.at(0.5f);
    assert(half.shape == nullptr && half.a == f0 && half.b == f1 && half.mix == 128);

    // The player shows the rest pose, enters, holds the expression, and exits back to the rest pose.
    ClipPlayer player{rest};
    AnimFrame f = player.update();
    assert(f.shape == &eyeNeutralClip && f.pose == 0);
    player.play(smile, Motion{400, 0, 0, 0, Curve::Smooth});
    now = 200;
    f = player.update();
    assert(f.shape == &eyeSmileVClip && f.pose > 0 && f.pose < 127);
    now = 500;
    f = player.update();
    assert(f.pose == 127 && !player.moving());
    player.exit();
    now = 800;
    f = player.update();
    assert(player.atNeutral() && f.shape == &eyeSmileVClip && f.pose == 0);

    // Back at neutral, the clip draws exactly what the rest pose draws.
    VectorRasterizer raster;
    uint8_t a[32 * 18], b[32 * 18];
    assert(raster.render(*f.shape, f.pose, a, 32, 18));
    assert(raster.render(eyeNeutralClip, 0, b, 32, 18));
    assert(memcmp(a, b, sizeof(a)) == 0);
}
