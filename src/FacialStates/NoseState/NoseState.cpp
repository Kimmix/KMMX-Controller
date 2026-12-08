#include "NoseState.h"
#include <Arduino.h>

void NoseState::update() {
    jelly.update(millis());
    FacePose pose = player.update();
    if (pose.shape && jelly.amount() != 0) {
        // Stretch about the seam, where this half meets its mirror, so the two halves never pull apart
        pose.pivotX = noseWidth;
        pose.pivotY = noseHeight / 2.0f;
        jelly.apply(pose);
    }
    display->drawNose(pose);
}

void NoseState::wobble(const WobbleStyle& style) {
    jelly.kick(style, millis(), FaceMotionConfig::noseWobbleDelayMs, FaceMotionConfig::noseWobble);
}
