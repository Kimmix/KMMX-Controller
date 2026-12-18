#include "NoseState.h"
#include <Arduino.h>

using namespace FaceMotionConfig;

namespace {
// How far the nose's wings lift (+) or droop (-) with each mouth expression, in pixels at its outer end, once the
// mouth is all the way into it. Mouths not listed leave the wings level.
struct MouthWings {
    const VectorClip* mouth;
    float px;
};
const MouthWings mouthWings[] = {
    {&mouthAngryClip, 1.0f},   // a snarl wrinkles it up
    {&mouthWahClip, 0.8f},     // a big grin scrunches it
    {&mouthDroolingClip, 0.4f},
    {&mouthBreathClip, 0.4f},  // the idle breath: a hair with every inhale
    {&mouthEEClip, 0.3f},
    {&mouthWorryClip, -0.9f},
    {&mouthPoutClip, -0.7f},
    {&mouthEhClip, -0.5f},
    {&mouthLowerClip, -0.3f},
};

// Steps of 1/32 px: a slow mouth (idle breathing) redraws the nose only when it has moved a visible bit.
float quantized(float px) { return roundf(px * 32) / 32; }
float clamped(float v, float limit) { return fmaxf(-limit, fminf(limit, v)); }
}  // namespace

void NoseState::update() {
    const unsigned long now = millis();
    const float dt = last ? (now - last) / 1000.0f : 0;
    last = now;
    jelly.update(now);
    FacePose pose(noseNeutralClip, 0);
    const float moved = clamped(quantized(shift.step(shiftTarget(), noseSpringHz, noseSpringDamping, dt)), maxNoseMovePx);
    const float wingTarget = wingsTarget(display->getLastMouthPose()) + approach * noseScrunchWingsPx;
    const float lift = clamped(quantized(wings.step(wingTarget, noseSpringHz, noseSpringDamping, dt)), maxNoseWingsPx);
    // Shorter about its top (the bottom gives way) and a little wider: pushed up by the mouth, or wincing at a
    // boop. All about the seam, so the two halves never pull apart. The jelly wobble rides on top, about the
    // nose's middle.
    const float pushed = moved < 0 ? noseSquash * fminf(1, -moved / noseSquashFullPx) : 0;
    const float squash = fminf(maxNoseSquash, pushed + quantized(approach) * noseScrunch);
    if (moved != 0 || lift != 0 || squash != 0 || jelly.amount() != 0) {
        pose.pivotX = noseWidth;
        pose.pivotY = 0;
        pose.scaleX *= (1 + squash * 0.5f) * jelly.scaleX();
        pose.scaleY *= (1 - squash) * jelly.scaleY();
        pose.dy += noseHeight / 2.0f * (1 - jelly.scaleY()) + moved;
        pose.skewY = lift / noseWidth;  // the outer end (x = 0) rises by `lift`, the seam stays put
    }
    FacePose left, right;
    placeOnHead(motion->head(), pose, pose, noseOffsetX, noseOffsetY, noseDepth, left, right, {motion->noseSize, float(noseWidth), noseHeight / 2.0f});
    display->drawNose(left, right);
}

// Where the mouth asks the nose to be: + = down. Exactly 0 while the mouth is at rest.
float NoseState::shiftTarget() {
    if (isnan(restTop)) {
        uint8_t* neutral = new uint8_t[mouthWidth * mouthHeight];
        if (display->renderOffscreen(FacePose(mouthNeutralClip, 0), neutral, mouthWidth, mouthHeight))
            restTop = topEdgeNearSeam(neutral, mouthWidth, mouthHeight, noseFollowColumns);
        delete[] neutral;
        if (isnan(restTop)) restTop = 0;
    }
    // The mouth's box ends at its last column with shape: the seam, as the neutral mouth's canvas did.
    const DrawnFeature& mouth = display->getLastMouth();
    if (!mouth.bitmap || !mouth.box.width) return 0;
    const float edge = mouth.box.y + topEdgeNearSeam(mouth.bitmap, mouth.box.width, mouth.box.height, noseFollowColumns);
    if (isnan(edge)) return 0;
    // Less the head's move there: the nose moves with the head itself, and follows only the mouth's own shape.
    float x = headPivotX, y = edge;
    motion->head().movePoint(x, y, mouthDepth);
    const float top = edge - (y - edge) - mouthOffsetY;
    // The resting mouth's top at its size setting (MouthState scales it about its middle row)
    const float rest = mouthHeight / 2.0f + motion->mouthSize * (restTop - mouthHeight / 2.0f);
    return clamped((top - rest) * noseFollow, maxNoseShiftPx);
}

// The wings for the mouth's expression, by how far into it the mouth is (past the end while it overshoots).
float NoseState::wingsTarget(const FacePose& mouth) {
    if (!mouth.shape || mouth.shape->last() == 0) return 0;
    for (const MouthWings& entry : mouthWings) {
        if (entry.mouth != mouth.shape) continue;
        const float into = fmaxf(0, fminf(1.25f, mouth.pose / mouth.shape->last()));
        return entry.px * into;
    }
    return 0;
}

void NoseState::wobble(const WobbleStyle& style) {
    jelly.kick(style, millis(), noseWobbleDelayMs, noseWobble);
}
