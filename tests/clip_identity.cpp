// A second file including the clips, for vector_clip's check that every file shares one copy of each.
#define PROGMEM
#include "Renderer/Clip.h"
#include "Vectors/eyes/eyeVectors.h"

const VectorClip* eyeSmileClipInAnotherFile() { return &eyeSmileClip; }
