# Bitmap render spec

How to render the eye and mouth bitmaps for the new animation engine.
Each animated shape is a **clip**: a strip of frames that morphs from the neutral face to the expression.
The engine handles all timing, easing, looping and reversing, and blends between neighbouring frames,
so the strip only has to describe the shape.

## Rules for every shape

| Rule | Detail |
|---|---|
| Canvas | Eye **32×18**, mouth **50×14**, row-major, 8-bit grayscale, no padding. |
| Side | Draw the left-panel feature only. The firmware mirrors it onto the right panel. |
| Brightness | Background `0`, solid `255`, anti-aliased edges. Pixels `<= 40` are not drawn (`minimumPixelBrightness`), so the visible anti-aliasing ramp is 41-255. Avoid large mid-gray areas. |
| Linear | One shape morph sampled at **even steps**. Linear interpolation only: no Bezier, no ease, no overshoot baked into the timing. Equal time between frames in the source animation. |
| Neutral start | Frame 1 of every **eye** strip is pixel-identical to `eyeDefault`. Frame 1 of every **mouth** strip is pixel-identical to `mouthDefault1` (the idle rest frame). Expressions then enter and exit without a pop. |
| One direction | Render neutral → expression only. The engine plays it backwards to exit. Blink and sleep are open → closed only. |
| Spacing | The fastest-moving edge moves **at most ~0.5 px per frame**. The frame counts below are starting points; if your new shape travels further, add frames: `frames ≈ travel_px / 0.5 + 1`. More frames never hurt (storage is not a concern). |
| Loop region | The end of the strip is the "alive" motion (squish, wiggle, tremble) the engine ping-pongs while the expression is held. Design the expression so the pose at `loopStart` and the last frame are both good resting poses. |

## Eye clips (32×18)

`loopStart` is the **0-based index** into the frames array (frame name number minus 1).
"none" = no loop: the engine holds the last frame, or drives the pose itself.

| Shape | Strip: frame 1 → last | Frames | Loop region | loopStart | Used by |
|---|---|---|---|---|---|
| Blink | open (= `eyeDefault`) → fully closed | 32 | none (played there and back) | - | blink, double blink |
| Sleep | open → fully closed | 96 | none (pose follows a 30 s timer) | - | sleep |
| Up | default → furthest look up | 32 | none | - | idle glances |
| LookSharp | default → furthest sharp look | 64 | none | - | idle glances |
| Arrow | default → arrow | 96 | last 35% | 62 | boop, arrow |
| Circle | default → O | 96 | last 20% | 77 | O-eye |
| Smile | default → smile | 128 | last 20% | 102 | smile, idle glance |
| Angry | default → angry | 32 | none (hold) | - | angry |
| Sharp | default → sharp | 64 | none (hold) | - | sharp |
| Sad | default → sad | 32 | last 40% | 19 | sad, idle glance |
| Cry | default → cry | 64 | last 25% | 48 | cry |
| Doubted | default → doubted | 96 | last 20% | 77 | doubted |
| Rounded | default → rounded | 64 | last 30% | 45 | rounded |
| Giggle | default → giggle | 64 | last 25% | 48 | giggle, idle glance |
| Unimpressed | default → unimpressed | 96 | last 30% | 67 | unimpressed, idle glance |

Idle glances stop partway along a strip (around 25-50% for Up and LookSharp, up to ~30% for the others),
so make the early part of those strips look good as a held pose.

### Single-frame eye bitmaps (`eyes/eyeBitmap.h`)

| Bitmap | Size | Notes |
|---|---|---|
| `eyeDefault` | 32×18 | Neutral eye. Frame 1 of every eye strip must match it. |
| `eyeHeart` | 32×18 | Static. |
| `eyeGoogly` | 32×18 | Outline only; the pupil is drawn on top. |
| `eyePupil` | 6×6 | Googly pupil. |

## Mouth clips (50×14)

| Shape | Strip: frame 1 → last | Frames | Loop region | loopStart | Used by |
|---|---|---|---|---|---|
| Default | rest → deepest sigh. Frames up to 87% are a normal breath, 87-100% is the extra sigh depth | 64 | engine-driven breathing | - | idle |
| AH, EE, OH, OO, TH (visemes) | closed (= `mouthDefault1`) → fully open | **128 each** | none (loudness picks the pose) | - | lip sync |
| Wah | closed → full wah | 32 | whole strip | 0 | wah |
| Eh | rest → eh | 96 | none (hold) | - | eh |
| Pout | rest → pout | 128 | last 33% | 86 | pout |
| Angry | rest → angry | 128 | last 33% | 86 | angry |
| Shock | rest → shock | 128 | last 33% | 86 | shock |
| Worry | rest → worry | 128 | last 33% | 86 | worry |
| Drooling | rest → drool | 96 | last 33% (breathing timing) | 64 | drooling |
| Lower | rest → lower | 64 | last 33% | 43 | lower |
| Small | rest → small | 64 | last 33% | 43 | small |

Viseme rules: all five visemes have the **same frame count** and an **identical frame 1**. Lip sync switches
shape at matching openings, so the same index must mean the same openness in every viseme.

Reused clips: boop uses **OH** (loop region = its last 33%, loopStart 86). Angry-boop uses **AH**: it opens
to ~33% and holds at ~20%, so the first third of AH must read well as an angry snarl.

### Single-frame mouth bitmaps (`mouth/mouthBitmap.h`)

| Bitmap | Size | Notes |
|---|---|---|
| `mouthDefault` | 50×14 | Static neutral mouth. |

## Header format (generator output)

One header per clip, in `eyes/`, `mouth/` or `mouth/viseme/`, named after the shape (`eyeSmile.h`).
Frame arrays are numbered from 1. After the frames, emit the pointer list and the clip:

```cpp
#pragma once
// eyeSmile - 32x18, 128 frames, loop from index 102

static const uint8_t PROGMEM eyeSmile1[576] = {0x00, 0x00, /* ... */};
static const uint8_t PROGMEM eyeSmile2[576] = {/* ... */};
// ...
static const uint8_t PROGMEM eyeSmile128[576] = {/* ... */};

static const uint8_t* const eyeSmileFrames[] = {eyeSmile1, eyeSmile2, /* ... */ eyeSmile128};
static const Clip eyeSmileClip = {eyeSmileFrames, 128, 102};
```

| Field | Value |
|---|---|
| `<name>Frames` | Every frame in order. |
| `Clip` | `{frames, frameCount, loopStart}`. `loopStart` is the 0-based index from the tables above. Use `0` when the clip has no loop region: whether a clip loops is set by its expression in the firmware, and a looping clip with `loopStart` 0 swings over the whole strip (Wah). `Clip` is defined in `src/Renderer/Clip.h`. |
| Array size | `576` bytes for eyes (32×18), `700` for mouths (50×14). |
| Naming | Use the `<name>Clip` suffix: plain names like `eyeSmile` and `eyeUp` are already single bitmaps in `eyeBitmap.h`. |

Add each new header to `eyes/eyeBitmaps.h` or `mouth/mouthBitmaps.h`.

## Checklist before committing a render

- [ ] Correct canvas size and array size (576 / 700).
- [ ] Frame 1 matches `eyeDefault` / `mouthDefault1` exactly.
- [ ] Rendered with linear interpolation and evenly spaced frames.
- [ ] No step where an edge jumps more than ~0.5 px (check with `tools/check_frames.py` once it lands in step 4).
- [ ] Loop region poses look right at both ends (`loopStart` and the last frame).
- [ ] Visemes: same frame count and identical frame 1 across AH, EE, OH, OO, TH.
- [ ] `loopStart` written into the `Clip` line.
