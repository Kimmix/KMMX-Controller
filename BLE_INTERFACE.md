# KMMX-Fursuit BLE Interface Specification

## Overview
This document defines the Bluetooth Low Energy (BLE) GATT profile for controlling the KMMX-Fursuit system. Client applications should implement this specification to communicate with the fursuit controller.

**Device Name:** `KMMX-Fursuit`
**Manufacturer ID:** `0xFFFF` (Custom)
**Manufacturer Data:** `KMMX` + Version `1.0`

## Hardware Versions

The KMMX controller supports two hardware versions with different capabilities:

| Feature | V2 | V4 |
|---------|----|----|
| Accelerometer | LIS3DH (0x18) | MPU6050 (0x68) |
| Status LED | WS2812 RGB (IO45) | SK6812 RGB (IO38) |
| Fan Control | ❌ Not available | ✅ Available |
| PSRAM | None | 8MB |

**Note:** Fan control characteristics (see below) are only available on **V4 hardware**. Clients should gracefully handle these characteristics being absent on V2 devices.

---

## Pairing

No pairing or encryption is required. Any client in range can use the operations listed for each characteristic.

---

## GATT Service

**Service UUID:** `c1449275-bf34-40ab-979d-e34a1fdbb129`

---

## Characteristics

### Display Control

| Name | UUID | Properties | Data Format | Description |
|------|------|------------|-------------|-------------|
| Display Brightness | `9fdfd124-966b-44f7-8331-778c4d1512fc` | READ, WRITE | `uint8_t` (0-100) | Controls overall display brightness. 0 = off, 100 = maximum brightness. |
| Display Color Mode | `f5a6b7c8-d9e0-4f5a-b0c1-2d3e4f5a6b7c` | READ, WRITE | `uint8_t` | Selects display color mode/pattern. Mode-specific values. |
| Display Effect Color 1 | `a6b7c8d9-e0f1-4a5b-c1d2-3e4f5a6b7c8d` | READ, WRITE | `uint8_t[3]` (RGB) | Primary effect color for gradients and dual patterns. Format: [R, G, B] (0-255 each). |
| Display Effect Color 2 | `b7c8d9e0-f1a2-4b5c-d2e3-4f5a6b7c8d9e` | READ, WRITE | `uint8_t[3]` (RGB) | Secondary effect color for gradients. Format: [R, G, B] (0-255 each). |
| Display Effect Option 1 | `c7d8e9f0-a1b2-4c5d-e2f3-4a5b6c7d8e9f` | READ, WRITE | `uint8_t` | Effect thickness parameter. Range depends on active effect. |
| Display Effect Option 2 | `e7f8a9b0-c1d2-4e5f-a2b3-4c5d6e7f8a9b` | READ, WRITE | `uint8_t` | Effect animation speed. Higher values = faster animation. |
| Display Effect Option 3 | `f7a8b9c0-d1e2-4f5a-b2c3-4d5e6f7a8b9c` | READ, WRITE | `uint8_t` (0/1) | Effect direction inversion. 0 = normal, 1 = inverted. |

### Facial Expressions

| Name | UUID | Properties | Data Format | Description |
|------|------|------------|-------------|-------------|
| Eye State | `49a36bb2-1c66-4e5c-8ff3-28e55a64beb3` | READ, WRITE | `uint8_t` | Changes eye expression state. See expression mapping below. |
| Mouth State | `f6a7b8c9-d0e1-4f5a-b1c2-3d4e5f6a7b8c` | READ, WRITE | `uint8_t` | Changes mouth expression state. See expression mapping below. |
| Viseme | `493d06f3-0fa0-4a90-88f1-ebaed0da9b80` | READ, WRITE | `uint8_t` (0-1) | Controls automatic viseme/lip-sync system. See values below. |

**Viseme Control Values:**
- **0**: Disable viseme (mouth returns to IDLE)
- **1**: Enable viseme (mouth enters TALKING mode with automatic lip-sync)

*Note: When enabled, the system automatically analyzes microphone input and generates mouth shapes (AH, EE, OH, OO, TH) based on frequency analysis.*

### Viseme tuning (settings v2, status v3)

The existing lip-sync on/off UUID is unchanged. The 13 old advanced viseme
characteristics are absent; their UUIDs are not repurposed. Discover the new
characteristics and check settings version 2 and status version 3 before enabling tuning. Unsupported/old firmware
keeps basic controls and shows **Update firmware to tune lip sync**. Old panels on
new firmware retain basic controls, but their cached advanced sliders are unsupported.

| Characteristic | UUID | Properties | Length |
|---|---|---|---|
| Viseme settings | `b9725d01-7546-4e0b-9b91-486e25012a02` | READ, WRITE | 10 bytes |
| Viseme status | `b9725d03-7546-4e0b-9b91-486e25012a02` | READ, NOTIFY | 16 bytes |
| Viseme scores | `b9725d05-7546-4e0b-9b91-486e25012a02` | READ, NOTIFY | 5 bytes |
| Viseme scale factors | `b9725d06-7546-4e0b-9b91-486e25012a02` | READ, WRITE | 11 bytes (v2), or write one byte `FF` to reset |

Scale factors are unsigned hundredths in v2: byte 0 = `02`, followed by five unsigned 16-bit little-endian values (0–500 = 0.00×–5.00×) in AH, EE, OH, OO, TH order. Write all five together. Invalid versions, lengths or values leave the active set intact. Readback always returns the 11-byte v2 frame. Changes affect scores and mouth selection on subsequent audio frames, survive disconnect, and reset to firmware defaults on reboot or reset command. Current defaults are 350, 130, 150, 110, 100. Panels can use score monitoring alone when this optional characteristic is absent.

Panel sensitivity sliders use a quadratic mapping: `round(500 * t²)` wire units for slider fraction `t` in 0–1. This gives lower sensitivities more travel while retaining zero and the full 5.0× range. Arrow keys adjust one firmware step (0.01×). Update both panel and firmware: legacy 5-byte writes are rejected, and the new panel disables sensitivity editing with an update message on legacy readback. Reset remains the single byte `FF`. The golden frame for 1.63×, 0.01×, 5.00×, 0.00×, 1.00× is `02 A3 00 01 00 F4 01 00 00 64 00`.

All multibyte fields are little-endian. Serialize fields explicitly, without C struct
padding. Each settings write replaces the complete record atomically.

| Settings offset | Type | Meaning / validation |
|---|---|---|
| 0 | uint8 | Version, exactly 2 |
| 1 | float32 | Fixed RMS opening threshold, 0–10,000 (0 keeps the gate open); default 700 |
| 5 | float32 | Mouth gain, 0.25–4; default 1 |
| 9 | uint8 | Response: 0 Snappy, 1 Natural (default), 2 Smooth |

Reject wrong lengths, unsupported versions, NaN/infinity, and invalid ranges/enums.
Rejection changes no settings. READ always returns
the canonical accepted values, including immediately after a rejected write. Inspect
status and compare readback; a successful transport write alone does not prove acceptance.
Default settings golden bytes: `02 00 00 50 41 00 00 80 3f 01`.

The former calibration command characteristic (`b9725d02-…`) is removed; its UUID is not reused.

| Status offset | Type | Meaning |
|---|---|---|
| 0 | uint8 | Version 3 |
| 1 | uint16 | Accepted settings revision |
| 3 | uint16 | Revision applied by audio processing |
| 5 | float32 | Latest DC-removed, unwindowed microphone RMS |
| 9 | uint8 | Gate: 0 closed, 1 open |
| 10 | uint8 | Selected shape: 0 AH, 1 EE, 2 OH, 3 OO, 4 TH |
| 11 | uint8 | Rendered opening level, 0–60 |
| 12 | uint8 | Reserved, always 0 |
| 13 | uint8 | Reserved, always 0 |
| 14 | uint8 | Mic: 0 Ready, 1 ReadError (recoverable), 2 InitError (reboot required) |
| 15 | uint8 | Last result: 0 OK, 1 Invalid, 3 AudioError (2 and 4–6 are retired) |

Revisions are session-local counters, start at 1, and wrap skipping 0; compare for
equality, not numerical ordering. Matching accepted/applied revisions mean the
settings reached processing. Mic faults can prevent application.
The status version changed because saved revision, save state, and storage errors
were removed. Update both panel and firmware for tuning; mismatched versions retain
basic controls. The status payload and UUIDs are unchanged. Settings use the original 10-byte v2 payload. Panels must check both versions
before tuning; basic lip-sync on/off remains compatible.

Status is sent at 10 Hz while connected, plus gate, revision, health, and
result transitions. READ is authoritative on reconnect; do not replay browser defaults.
The gate is independent of whether a temporary expression is showing; opening is zero
when lip-sync animation is inactive. A closed gate may have a nonzero closing-animation
level.

**Signal behavior:** Open at RMS >= threshold. Close after 80 ms continuously below
80% of threshold. A threshold change re-evaluates on the next audio frame without the
old hold timer. Sustained speech never changes the threshold. While open, target
opening is `pow(clamp(max(RMS - threshold, 0) * gain / 80, 0, 1), 0.8)`; otherwise zero. At defaults the target starts above RMS 700 and reaches full
opening at RMS 780. Response attack/
release constants in milliseconds: Snappy 25/70, Natural 50/120, Smooth 90/200.
The 16 kHz, 512-sample Hann analysis window spans 32 ms and advances by 256 samples (16 ms); browser writes also incur
BLE/queue latency. Shape switching needs a continuous 15% winning margin for 32 ms.

**Session-only tuning:** Settings live in RAM. Every reboot restores
threshold 700, mouth gain 1, and Natural response. Temporary expressions
and BLE disconnects preserve tuning while the controller remains powered.
There are no viseme NVS reads, writes, save timers, retries, or save indicators.
Previously saved viseme records are ignored and left untouched; unrelated NVS data
is unchanged. Returning to older firmware may read its previously saved record.
Removing persistence reduces status from 19 to 16 bytes; it does not remove a BLE
characteristic because persistence never had a dedicated characteristic.

**Panel:** Noise rejection and mouth size use logarithmic mappings
`low * pow(high/low, t)` for slider fraction t in 0–1. Display pending edits separately
from accepted readback; serialize settings writes and reads and keep only the latest
queued slider update. Response presets adjust timing only; keep Mouth size logarithmic. Use the same linear meter scale for signal and threshold:
`max(100, threshold * 1.25)`. Show actionable mic failures and explain that reboot resets tuning.

### Live orientation (v2)

| Characteristic | UUID | Properties | Length |
|---|---|---|---|
| Orientation | `b9725d04-7546-4e0b-9b91-486e25012a02` | READ, NOTIFY | 10 bytes |

| Offset | Type | Meaning |
|---|---|---|
| 0 | uint8 | Version, exactly 2 |
| 1 | uint8 | Status: 0 unsupported, 1 unavailable, 2 ready |
| 2 | float32 | Pitch in degrees |
| 6 | float32 | Roll in degrees |

Multibyte fields are explicitly serialized little-endian, without struct padding.
All angles come from the same sensor-task sample. V4 reuses the existing MPU6050
fusion and reports unavailable until the first finite sample from an initialized
sensor. Non-finite samples report unavailable. V2 exposes this characteristic but
reports unsupported. Non-ready packets contain zero angles; never display those
zeros as measurements. The ready golden packet for pitch -45, roll 90 is
`02 02 00 00 34 c2 00 00 b4 42`.

READ returns the latest snapshot. Notifications use a nominal 100 ms cadence while
connected and are delivered to subscribers. Subscribe and READ on every connection;
clear readings on disconnect, subscription failure, invalid data, or two seconds
without a valid packet. Reject wrong lengths, unknown versions/status values, and
non-finite ready angles. Treat an absent characteristic as older firmware; basic
controls remain usable.

Panel motion settings display pitch and roll to one decimal place, with meter
ranges ±90° and ±180° respectively. Clamp only the visual fill, retaining
the actual numeric reading. Values follow the existing sensor-coordinate conventions.
Yaw tracking and its payload field have been removed. Update both panel and firmware
for orientation v2; v1 packets are unsupported. Recenter (below) makes the current pose level; later packets report pitch and roll relative to it. This stream is independent of lip sync
and motion-feature enable flags.

### Display FPS

| Characteristic | UUID | Properties | Length |
|---|---|---|---|
| Display FPS | `b9725d07-7546-4e0b-9b91-486e25012a02` | READ, NOTIFY | 2 bytes |

| Offset | Type | Meaning |
|---|---|---|
| 0 | uint8 | Measured HUB75 render FPS, rounded, clamped 0–255 |
| 1 | uint8 | Target FPS (panel refresh rate), clamped 0–255 |

Notifies every 250 ms while connected. Optional: panels hide the device reading when it is absent.

### Face size

| Characteristic | UUID | Properties | Length |
|---|---|---|---|
| Face Sizes | `b9725d08-7546-4e0b-9b91-486e25012a02` | READ, WRITE | 3 bytes |

| Offset | Type | Meaning |
|---|---|---|
| 0 | uint8 | Eye size, percent (50–200, 100 = as drawn) |
| 1 | uint8 | Mouth size, percent (50–200) |
| 2 | uint8 | Nose size, percent (50–200) |

Always write all three bytes. A write that is not exactly 3 bytes, or has a byte outside 50–200, is rejected and
changes nothing; after any write the readable value is the sizes in use. The controller saves the sizes in flash, so
they survive a restart: read them on connect rather than writing defaults. Eyes scale about their own centre; the
mouth and nose scale about the centre seam (the inner edge of each half, at its middle row) so their mirrored halves
stay joined, and the nose rides on the mouth's top edge as the mouth grows. The heart and googly eyes, and the
tear, blush and spiral effects, keep their size. Optional: vector-face firmware only; panels hide the control
when it is absent.

### LED Brightness Control

| Name | UUID | Properties | Data Format | Description |
|------|------|------------|-------------|-------------|
| Horn Brightness | `a1b2c3d4-e5f6-4a5b-8c9d-0e1f2a3b4c5d` | READ, WRITE | `uint8_t` (0-100) | Controls horn LED brightness. 0 = off, 100 = maximum. |
| Cheek Brightness | `b2c3d4e5-f6a7-4b5c-9d0e-1f2a3b4c5d6e` | READ, WRITE | `uint8_t` (0-100) | Controls cheek LED brightness. 0 = off, 100 = maximum. |
| Cheek Background Color | `c3d4e5f6-a7b8-4c5d-9e0f-1a2b3c4d5e6f` | READ, WRITE | `uint8_t[3]` (RGB) | Sets cheek background color. Format: [R, G, B] (0-255 each). |
| Cheek Fade Color | `d4e5f6a7-b8c9-4d5e-9f0a-1b2c3d4e5f6a` | READ, WRITE | `uint8_t[3]` (RGB) | Sets cheek fade/transition color. Format: [R, G, B] (0-255 each). |

### System Control

| Name | UUID | Properties | Data Format | Description |
|------|------|------------|-------------|-------------|
| Firmware Commit | `b9725d09-7546-4e0b-9b91-486e25012a02` | READ | UTF-8 text without a terminator | First 12 hex digits of the firmware's build-time Git commit, with `-dirty` when the checkout had staged, unstaged, or untracked changes. Source archives without Git metadata report `unknown`. Older firmware may omit this characteristic. |
| Reboot | `e5f6a7b8-c9d0-4e5f-a0b1-2c3d4e5f6a7b` | WRITE | `uint8_t` (0/1) | Triggers system reboot. Write non-zero value to reboot. |
| Slot Machine Enable | `a1a2a3a4-b1b2-4c1c-d1d2-e1e2e3e4e5f5` | READ, WRITE | `uint8_t` (0/1) | `1` starts game mode; `0` stops it and restores the normal face. |
| Slot Machine Spin | `b9725d0a-7546-4e0b-9b91-486e25012a02` | WRITE | `uint8_t` (non-zero) | Spins the reels as a boop does. Ignored while game mode is off or the reels are already spinning; zero is rejected. Older firmware may omit this characteristic. |
| Recenter | `b9725d0b-7546-4e0b-9b91-486e25012a02` | WRITE | `uint8_t` (non-zero) | The head pose at the next sensor sample becomes level: Orientation then reports pitch and roll relative to it. Kept in RAM until the next recenter or reboot; gestures are unaffected. Zero is rejected. Older firmware may omit this characteristic. |

While game mode is enabled, a completed proximity boop, or a write to Slot Machine Spin, spins the three reels. Holding the sensor does not repeat a spin; the player must release and boop again. Wins flash the horn LED, losses dim it, and its previous brightness is restored after the result. The proximity sensor cannot start game mode by itself.

### Motion Detection & Glitch Control

| Name | UUID | Properties | Data Format | Description |
|------|------|------------|-------------|-------------|
| Glitch Trigger | `a1a2a3a4-b1b2-4c1c-d1d2-e1e2e3e4e5f1` | WRITE | `uint8_t` (0-100) | Manually triggers a glitch effect with specified intensity. 0 = subtle, 100 = maximum intensity. |
| Motion Enable Flags | `a1a2a3a4-b1b2-4c1c-d1d2-e1e2e3e4e5f2` | READ, WRITE | `uint8_t` (bitfield) | Enable/disable motion detection features. Bit 0: Tap Detection, Bit 1: Petting Detection, Bit 2: Tilt Detection, Bit 3: Upside Down Detection, Bit 4: Boop Toggle. |
| Tap Sensitivity | `a1a2a3a4-b1b2-4c1c-d1d2-e1e2e3e4e5f3` | READ, WRITE | `uint8_t` (0-100) | Adjusts tap detection sensitivity. 0 = very sensitive (light taps), 100 = requires hard taps. |
| Glitch Intensity | `a1a2a3a4-b1b2-4c1c-d1d2-e1e2e3e4e5f4` | READ, WRITE | `uint8_t` (0-100) | Controls automatic glitch effect intensity range. 0 = subtle glitches, 100 = dramatic glitches. Affects duration, row count, and visual intensity. |

**Motion Enable Flags Bitfield:**
- **Bit 0 (0x01)**: Enable Tap Detection (triggers glitch on tap)
- **Bit 1 (0x02)**: Enable Petting Detection (triggers smile on repeated pats)
- **Bit 2 (0x04)**: Enable Tilt Detection (triggers expressions on head tilt)
- **Bit 3 (0x08)**: Enable Upside Down Detection (triggers crying when held upside down)
- **Bit 4 (0x10)**: Enable Boop Toggle (triggers boop interaction)

**Example:** `0x09` (binary: 1001) = Tap Detection + Upside Down Detection enabled

---

### Fan Control (V4 Only)

**⚠️ V4 Hardware Only:** These characteristics are only available on KimmixControllerV4 boards. V2 boards do not have fan control hardware.

| Name | UUID | Properties | Data Format | Description |
|------|------|------------|-------------|-------------|
| Fan Speed | `f1f2f3f4-a1a2-4b1b-c1c2-d1d2d3d4d5f1` | READ, WRITE | `uint8_t` (0-100) | Controls fan speed. 0 = off, 100 = maximum speed. Smooth transitions are applied automatically. |

**Fan Behavior Notes:**
- **Graceful Degradation**: Controller operates normally without fan connected.
- **Safe Defaults**: Fan speed is 0 on boot.
- **Smooth Transitions**: Speed changes use automatic fade transitions.
- **PWM Control**: 4-pin PWM (25kHz, 8-bit) via TXU0202DCUR level shifter.

---

## Color Behavior
- **Display Effect Color 1**: Sets gradient top color, dual spiral color, and dual circle color
- **Display Effect Color 2**: Sets gradient bottom color only; Color 1 is preserved for dual patterns

---

## Characteristic Summary by Hardware Version

### Available on Both V2 and V4
✅ Display Brightness
✅ Display Color Mode
✅ Display Effect Colors (1, 2)
✅ Display Effect Options (1, 2, 3)
✅ Eye State
✅ Mouth State
✅ Viseme
✅ Viseme Settings v2, Scales, Status v3 (3)
✅ Viseme scores
✅ Orientation v2 (reports unsupported on V2)
✅ Display FPS
✅ Horn Brightness
✅ Cheek Brightness
✅ Cheek Background Color
✅ Cheek Fade Color
✅ Firmware Commit
✅ Reboot
✅ Slot Machine Enable
✅ Slot Machine Spin
✅ Recenter
✅ Glitch Trigger
✅ Motion Enable Flags
✅ Tap Sensitivity
✅ Glitch Intensity

### V4 Only
🆕 Fan Speed
🆕 Face Sizes (vector-face firmware)

**Total Characteristics:**
- V2: 29 characteristics
- V4: 31 characteristics (29 + fan control + face sizes)

---

## Revision History

| Version | Date | Changes |
|---------|------|---------|
| 1.0 | Initial | Original KMMX-Fursuit BLE specification (V2 hardware) |
| 2.0 | 2026-06 | Added V4 hardware support, fan control characteristics, hardware version documentation |
| 2.1 | 2026-07 | Added BLE-controlled slot machine game mode |
| 2.2 | 2026-12 | Added face sizes (eye, mouth and nose size, saved on the controller) |
| 2.3 | 2026-12 | Added Slot Machine Spin and Recenter commands; noise gate threshold may be 0 |

Viseme session-only tuning revision: 2026-11-07. See protocol and compatibility above.
