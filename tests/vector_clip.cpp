// Clips through ClipPlayer: the rest pose, entering, holding and exiting, and what the display gets to draw.
#include <cassert>
#include <cstring>

#define PROGMEM
#include "Renderer/ClipPlayer.h"
#include "Renderer/VectorRasterizer.h"
#include "Vectors/eyes/eyeVectors.h"

static unsigned long now = 0;
unsigned long millis() { return now; }

int main() {
    // The generated clip keeps its frame timeline.
    assert(eyeSmileClip.frameCount == 128 && eyeSmileClip.loopStart == 102 && eyeSmileClip.last() == 127);
    assert(eyeNeutralClip.last() == 0);

    // A bitmap converts to a frame with no clip.
    static const uint8_t image[1] = {255};
    const AnimFrame still = image;
    assert(still.bitmap == image && still.shape == nullptr);

    // The player shows the rest pose, enters, holds the expression, and exits back to the rest pose.
    ClipPlayer player{eyeNeutralClip};
    AnimFrame f = player.update();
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
}
