# Vector clip spec

The format of the vector clip headers that KMMX-BitmapTool writes from `art/Faces.vectorcraft`
and the firmware rasterizes at runtime. Regenerate them with `npm run build:firmware` in the tool.

A clip has a **pose timeline** in frames: `frameCount` and `loopStart` come from `Faces.clips.json`, and
`ClipPlayer`, `EyeState` and `MouthState` move along it in frame units. The clip stores only its **key poses** at
whole frame positions. The firmware interpolates
the points linearly between neighbouring keys and rasterizes the result.

## Geometry

| Rule | Detail |
|---|---|
| Canvas | Eye **32×18**, mouth **50×14**, nose **8×5** pixels, origin top-left, y down. Left-panel feature only; the firmware mirrors it. The firmware places this canvas at the feature's offset on the panel and draws only the box around the shape, so a shape may move past the canvas edges: only the panel's edges clip it. |
| Shapes | Closed, filled cubic Bézier contours. Fill rule **non-zero**. White on black, no strokes. |
| Topology | Every pose of a kind (eye, mouth) has the same contours, in the same order, with the same anchor counts: the Neutral pose's. The tool already enforces this. |
| Contour order | Shapes sorted by name (e.g. `Cheek`, `Eye`), then sub-path order within the shape. Fixed per kind, the same in every header. |
| Anti-aliasing | Exact-area coverage, 0-255. Pixels `<= 50` are not drawn (`minimumPixelBrightness` in `src/config.h`). |

## Numbers

- Coordinates are `int16_t` in **1/64 pixel** (`value = round(px * 64)`), range ±511 px. The tool fails the build if a
  value does not fit.
- One anchor is **6 values**, in this order: `px, py, inx, iny, outx, outy` (the anchor point, its incoming handle,
  its outgoing handle; a handle with no offset equals the anchor point).
- A contour with `n` anchors has `n` cubic segments: anchor `i` → anchor `(i+1) % n`, control points
  `anchor[i].out`, `anchor[i+1].in`.

## Keys

- A key is `{frame, points}`. `frame` is a whole frame index `0 .. frameCount-1`, keys strictly increasing.
- The first key is at frame `0` and is the Neutral pose, point for point.
- The last key is at `frameCount - 1`.
- Key layout follows the tool's `keyPoses()`: Neutral at 0, `mid` poses spread evenly, the expression at
  `loopStart` when there is a `loop` pose (else at the last frame), the `loop` pose at the last frame.
- Pose `p` between keys `a` and `b`: `t = (p - a.frame) / (b.frame - a.frame)`, every value `a + (b - a) * t`,
  kept as a float (not rounded back to 1/64 px) and handed to the rasterizer as is.
- A pose a little before the first key or after the last extrapolates that end segment (`t` down to -0.25 or up to
  1.25, `VectorRasterizer::maxOvershoot`), so an entrance can overshoot the expression and settle back. Further out
  it holds at that limit.
- Because every clip of a kind shares one topology, the firmware also blends points across clips (crossfading one
  expression into the next) and moves, scales or skews the whole shape (gaze, squash, nose wings) before rasterizing.
- Without a `loop` artboard a clip has keys only at `0` and `frameCount - 1` (plus any `mid` keys), and `loopStart`
  is timing metadata: the loop region is the last stretch of the plain morph.

## Firmware types (`src/Renderer/VectorClip.h`)

```cpp
struct VectorTopology {
    const uint8_t* contourSizes;  // anchors per contour
    uint8_t contourCount;
    uint16_t anchorCount;         // sum of contourSizes
};

struct VectorKey {
    uint16_t frame;               // whole frame index on the clip timeline
    const int16_t* points;        // anchorCount * 6 values, 1/64 px
};

struct VectorClip {
    const VectorTopology* topology;
    const VectorKey* keys;
    uint8_t keyCount;
    uint16_t frameCount;          // from Faces.clips.json
    uint16_t loopStart;           // from Faces.clips.json
};
```

## Header files (generator output)

Written under `src/Vectors/`, in `eyes/`, `mouth/`, `mouth/viseme/` and `nose/`. The firmware calls the type `Clip`
(`using Clip = VectorClip` in `src/Renderer/Clip.h`) and includes everything through `src/Vectors/Vectors.h`.

`eyes/eyeTopology.h`, `mouth/mouthTopology.h` and `nose/noseTopology.h`, one per kind, with the topology and the Neutral pose as a
one-key clip (what the player shows before any clip plays):

```cpp
#pragma once
// eye topology - 32x18, contours: Cheek 9, Eye 30
// Generated from Faces.vectorcraft

inline const uint8_t PROGMEM eyeContourSizes[] = {9, 30};
inline const VectorTopology eyeTopology = {eyeContourSizes, 2, 39};

inline const int16_t PROGMEM eyeNeutralPoints[234] = {/* 39 anchors * 6 */};
inline const VectorKey eyeNeutralKeys[] = {{0, eyeNeutralPoints}};
inline const VectorClip eyeNeutralClip = {&eyeTopology, eyeNeutralKeys, 1, 1, 0};
```

One header per clip, named after the clip (`eyeSmile.h`), including its kind's topology header:

```cpp
#pragma once
// eyeSmile - vector, 32x18, 128 frames, loop from index 102, 2 keys
// Generated from Faces.vectorcraft
#include "eyeTopology.h"

inline const int16_t PROGMEM eyeSmileKey1[234] = {/* ... */};
inline const VectorKey eyeSmileKeys[] = {{0, eyeNeutralPoints}, {127, eyeSmileKey1}};
inline const VectorClip eyeSmileClip = {&eyeTopology, eyeSmileKeys, 2, 128, 102};
```

With an `eye/Smile loop` artboard the same clip would have 3 keys: `{0, Neutral}`, `{102, Smile}`, `{127, Smile loop}`.

- Key 0 reuses `<kind>NeutralPoints` instead of a copy.
- Every declaration is `inline const`, never `static const`: one shared copy for the whole firmware, so a clip's
  address names it in any file (NoseState matches the mouth on screen by address) and flash holds each clip once.
- Viseme headers in `mouth/viseme/` include `"../mouthTopology.h"`; `mouth/mouthVectors.h` includes them as
  `"viseme/mouthAH.h"`.
- Limits the types impose (the tool enforces them): at most 255 anchors per contour, 255 contours and 255 keys per
  clip, frame counts within `uint16_t`.
- `eyes/eyeVectors.h`, `mouth/mouthVectors.h` and `nose/noseVectors.h` include every clip header of their kind, so a new clip needs no
  hand edit.
- Visemes (AH, EE, OH, OO, TH) keep equal `frameCount`, as today.

## Checklist

- [ ] Every value fits `int16_t` at 1/64 px.
- [ ] Key 0 is at frame 0 and equals Neutral; the last key is at `frameCount - 1`; frames strictly increase.
- [ ] Contour order and anchor counts match the kind's topology header.
- [ ] `npm run verify:vector` in the tool passes (it also compares every frame with the tool's bitmap build).
