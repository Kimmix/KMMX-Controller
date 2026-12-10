#pragma once

#include <math.h>

#include "Devices/LEDMatrixDisplay/Hub75DMA.h"
#include "Vectors/Vectors.h"
#include "Renderer/FaceMotion.h"

/**
 * The nose, drawn from its vector clip like the eyes and mouth (art: nose/Neutral in Faces.vectorcraft). It wobbles
 * with the face on a boop. The sheet has only the neutral nose, so it is always shown at rest; give the nose a
 * ClipPlayer (as EyeState has) once a second nose clip exists.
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
    // A jelly wobble with the eyes' and mouth's (on a boop, with the heart).
    void wobble(const WobbleStyle& style);
    // How close a boop hand is: 0 = none, 1 = closest (EyeState::boopCloseness, already smoothed).
    void setApproach(float closeness) { approach = closeness; }
    // Pixels the nose lags behind a head nod (+ = down): a share of the eyes' (FaceMotion::nod).
    void setNod(float px) { nod = px; }

   private:
    Hub75DMA* display;
    Jelly jelly;
    float restTop = NAN;    // the neutral mouth's top edge near the seam
    Spring shift;           // pixels, + = down
    Spring wings;           // pixels the outer ends rise, + = up
    float approach = 0;
    float nod = 0;
    unsigned long last = 0;

    float shiftTarget();
    static float wingsTarget(const FacePose& mouth);
};
