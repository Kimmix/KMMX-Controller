#include "NoseState.h"
#include <Arduino.h>

using namespace FaceMotionConfig;

void NoseState::update() {
    const unsigned long now = millis();
    jelly.update(now);
    FacePose pose = player.update();
    if (pose.shape) {
        const float moved = mouthShift(now);
        // Pushed up: shorter about its top (the bottom gives way) and a little wider, about the seam so the two
        // halves never pull apart. The jelly wobble rides on top, still about the nose's middle.
        const float pushed = moved < 0 ? noseSquash * fminf(1, -moved / noseSquashFullPx) : 0;
        if (moved != 0 || jelly.amount() != 0) {
            pose.pivotX = noseWidth;
            pose.pivotY = 0;
            pose.scaleX *= (1 + pushed * 0.5f) * jelly.scaleX();
            pose.scaleY *= (1 - pushed) * jelly.scaleY();
            pose.dy += noseHeight / 2.0f * (1 - jelly.scaleY()) + moved;
        }
    }
    display->drawNose(pose);
}

// How far the nose follows the mouth this frame, smoothed: + = down. Exactly 0 while the mouth is at rest, so a
// still nose stays cached.
float NoseState::mouthShift(unsigned long now) {
    if (isnan(restTop)) {
        uint8_t* neutral = new uint8_t[mouthWidth * mouthHeight];
        if (display->renderOffscreen(FacePose(mouthNeutralClip, 0), neutral, mouthWidth, mouthHeight))
            restTop = topEdgeNearSeam(neutral, mouthWidth, mouthHeight, noseFollowColumns);
        delete[] neutral;
        if (isnan(restTop)) restTop = 0;
    }
    float target = 0;
    const uint8_t* mouth = display->getLastMouthBitmap();
    const float top = mouth ? topEdgeNearSeam(mouth, mouthWidth, mouthHeight, noseFollowColumns) : NAN;
    if (!isnan(top)) target = fmaxf(-maxNoseShiftPx, fminf(maxNoseShiftPx, (top - restTop) * noseFollow));

    const float dt = last ? (now - last) / 1000.0f : 0;
    last = now;
    shift += (target - shift) * (1 - expf(-dt / noseFollowSec));
    if (fabsf(target - shift) < 0.01f) shift = target;  // land exactly, so the pose stops changing
    // In 1/32 px steps: a slow mouth (idle breathing) redraws the nose only when it has moved a visible bit.
    return roundf(shift * 32) / 32;
}

void NoseState::wobble(const WobbleStyle& style) {
    jelly.kick(style, millis(), noseWobbleDelayMs, noseWobble);
}
