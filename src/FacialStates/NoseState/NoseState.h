#pragma once

#include "Devices/LEDMatrixDisplay/Hub75DMA.h"
#include "Vectors/Vectors.h"
#include "Renderer/ClipPlayer.h"
#include "Renderer/FaceMotion.h"

/**
 * The nose, drawn from its vector clips like the eyes and mouth (art: nose/... artboards in Faces.vectorcraft).
 * One ClipPlayer draws it, so a nose clip crossfades in and out like any other, and it wobbles with the face on a
 * boop. Today the sheet has only nose/Neutral; a new nose/<Name> artboard becomes noseNameClip, ready for play().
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

   private:
    Hub75DMA* display;
    ClipPlayer player{noseNeutralClip};
    Jelly jelly;
};
