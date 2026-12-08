#pragma once

#include <math.h>

#include "Devices/LEDMatrixDisplay/Hub75DMA.h"
#include "Vectors/Vectors.h"
#include "Renderer/ClipPlayer.h"
#include "Renderer/FaceMotion.h"

/**
 * The nose, drawn from its vector clips like the eyes and mouth (art: nose/... artboards in Faces.vectorcraft).
 * One ClipPlayer draws it, so a nose clip crossfades in and out like any other, and it wobbles with the face on a
 * boop. Today the sheet has only nose/Neutral; a new nose/<Name> artboard becomes noseNameClip, ready for play().
 *
 * It rides on the mouth: each frame it reads the top edge of the mouth just drawn, next to the seam, and follows a
 * share of how far that edge has moved from the neutral mouth's (FaceMotionConfig::noseFollow), squashing a little
 * when pushed up. Its wings lift or droop with the mouth's expression, and it winces as a boop hand closes in.
 * Position and wings move on springs, so they pop past their mark and settle. Update it after the mouth.
 */
class NoseState {
   public:
    explicit NoseState(Hub75DMA* display) : display(display) {}
    void update();
    // Plays a nose clip (entering, then looping or holding as the motion says); rest() plays back to neutral.
    void play(const Clip& clip, const Motion& motion) { player.play(clip, motion); }
    void rest() { player.exit(); }
    // A jelly wobble with the eyes' and mouth's (on a boop, with the heart).
    void wobble(const WobbleStyle& style);
    // How close a boop hand is: 0 = none, 1 = closest (EyeState::boopCloseness, already smoothed).
    void setApproach(float closeness) { approach = closeness; }

   private:
    Hub75DMA* display;
    ClipPlayer player{noseNeutralClip};
    Jelly jelly;
    float restTop = NAN;    // the neutral mouth's top edge near the seam
    Spring shift;           // pixels, + = down
    Spring wings;           // pixels the outer ends rise, + = up
    float approach = 0;
    unsigned long last = 0;

    float shiftTarget();
    static float wingsTarget(const FacePose& mouth);
};
