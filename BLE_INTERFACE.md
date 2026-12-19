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

Display colour mode, effect colours and options, the display, horn and cheek brightness, the cheek colours, and the
eye and mouth expression are set through the grouped records (see Grouped records).

### Facial Expressions

| Name | UUID | Properties | Data Format | Description |
|------|------|------------|-------------|-------------|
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

### Grouped records

Three characteristics each carry, in one record, values that panels change together. A write applies every field
at the same frame boundary, so no frame shows a palette's new colours on the old effect or the new eyes with the old
mouth. They are the only way to set these values (see Compatibility).

| Record | UUID | Properties | Length | Carries |
|---|---|---|---|---|
| Display effect | `b9725d0c-7546-4e0b-9b91-486e25012a02` | READ, WRITE | 11 bytes | Colour mode, effect colours 1 and 2, thickness, speed, direction |
| Lighting | `b9725d0d-7546-4e0b-9b91-486e25012a02` | READ, WRITE | 10 bytes | Display, horn and cheek brightness, cheek background and fade colours |
| Face state | `b9725d0e-7546-4e0b-9b91-486e25012a02` | READ, WRITE | 3 bytes | Eye state, mouth state |

`b9725d02-…` stays retired and is not reused. None of the records notifies.

**Rules shared by the three records**

- Byte 0 is the record version, exactly `1`. A later layout gets a new version, not a reinterpretation of version 1.
- Every field is a single byte (colours are `[R, G, B]`), so there is no endianness or struct padding to get wrong.
- A write must be the full record. A wrong length, an unsupported version, or any field out of range is rejected and
  changes nothing.
- An accepted write is applied as one change, at a frame boundary: no frame shows some fields new and others old.
  The write response is sent once the change is applied, so a read after it returns the new values.
- READ always returns the values in use, including right after a rejected write. As with Viseme settings, a successful
  transport write alone does not prove acceptance: compare the readback.
- All records fit in one notification-sized payload (20 bytes or less).
- None of these values is saved: they return to firmware defaults on restart.

**Display effect (11 bytes)**

| Offset | Type | Meaning / validation |
|---|---|---|
| 0 | uint8 | Version, exactly 1 |
| 1 | uint8 | Color mode 0–5 (see below); any other value is rejected |
| 2 | uint8[3] | Effect color 1, `[R, G, B]` |
| 5 | uint8[3] | Effect color 2, `[R, G, B]` |
| 8 | uint8 | Thickness, 0–255 (dual spiral and dual circle) |
| 9 | uint8 | Speed, 0–255; higher is faster |
| 10 | uint8 | Direction: 0 normal, 1 inverted; anything else rejected |

Color modes: 0 gradient, 1 spiral, 2 plasma, 3 radial pulse, 4 dual spiral, 5 dual circle. Color 1 sets the gradient
top and the dual spiral and dual circle colour; color 2 sets the gradient bottom.

Golden bytes for Spiral, `#FF446C`, `#4276FF`, thickness 128, speed 200, inverted: `01 01 ff 44 6c 42 76 ff 80 c8 01`.

**Lighting (10 bytes)**

| Offset | Type | Meaning / validation |
|---|---|---|
| 0 | uint8 | Version, exactly 1 |
| 1 | uint8 | Display brightness, 0–100 (100 = full panel brightness) |
| 2 | uint8 | Horn brightness, 0–100 |
| 3 | uint8 | Cheek brightness, 0–100 |
| 4 | uint8[3] | Cheek background color, `[R, G, B]` |
| 7 | uint8[3] | Cheek fade color, `[R, G, B]` |

All three are percent: values above 100 are rejected, 0 is off and 100 is the hardware's full brightness. The
controller drives the HUB75 panel and the cheek LEDs at a 0–255 level: the record converts display and cheek with
`round(v × 255 / 100)` and reads back with `round(level × 100 / 255)`, so every value reads back as written. After a
restart the panel starts at full brightness and reads as 100.

The horn field is the user's setting, not the level a fade is passing through. While game mode flashes or dims the
horn, READ still returns the setting, and a write during a game updates the brightness restored after the result
(it shows at once unless a cue is playing).

Golden bytes for display 80, horn 15, cheek 15, `#FF446C`, `#F9826C`: `01 50 0f 0f ff 44 6c f9 82 6c`.

**Face state (3 bytes)**

| Offset | Type | Meaning / validation |
|---|---|---|
| 0 | uint8 | Version, exactly 1 |
| 1 | uint8 | Eye state 0–13 (see below); any other value is rejected |
| 2 | uint8 | Mouth state 0–9 (see below); any other value is rejected |

Eye states: 0 idle, 1 googly, 2 heart, 3 smile, 4 angry, 5 sad, 6 arrow, 7 O-eye, 8 cry, 9 doubted, 10 rounded,
11 sharp, 12 giggle, 13 unimpressed. Mouth states: 0 idle, 1 wah, 2 eh, 3 pout, 4 drooling, 5 angry, 6 lower,
7 shock, 8 small, 9 worry.

A write sets the eye, then the mouth, with no frame drawn between them; this applies while lip sync is on and while
a gesture shows a temporary expression as well. READ returns the last eye and mouth written (0 and 0 after a restart);
gestures and lip sync do not change it.

Golden bytes for eye 2, mouth 3: `01 02 03`.

**Compatibility**

- The separate characteristics these records replace were removed in 3.0. Panels before 3.0 require them and cannot
  pair with 3.0 firmware; 3.0 panels need the three records.
- The 13 removed UUIDs are retired and must not be reused:

| Removed characteristic | Retired UUID | Now in |
|---|---|---|
| Display Brightness | `9fdfd124-966b-44f7-8331-778c4d1512fc` | Lighting |
| Display Color Mode | `f5a6b7c8-d9e0-4f5a-b0c1-2d3e4f5a6b7c` | Display effect |
| Display Effect Color 1 | `a6b7c8d9-e0f1-4a5b-c1d2-3e4f5a6b7c8d` | Display effect |
| Display Effect Color 2 | `b7c8d9e0-f1a2-4b5c-d2e3-4f5a6b7c8d9e` | Display effect |
| Display Effect Option 1 | `c7d8e9f0-a1b2-4c5d-e2f3-4a5b6c7d8e9f` | Display effect |
| Display Effect Option 2 | `e7f8a9b0-c1d2-4e5f-a2b3-4c5d6e7f8a9b` | Display effect |
| Display Effect Option 3 | `f7a8b9c0-d1e2-4f5a-b2c3-4d5e6f7a8b9c` | Display effect |
| Horn Brightness | `a1b2c3d4-e5f6-4a5b-8c9d-0e1f2a3b4c5d` | Lighting |
| Cheek Brightness | `b2c3d4e5-f6a7-4b5c-9d0e-1f2a3b4c5d6e` | Lighting |
| Cheek Background Color | `c3d4e5f6-a7b8-4c5d-9e0f-1a2b3c4d5e6f` | Lighting |
| Cheek Fade Color | `d4e5f6a7-b8c9-4d5e-9f0a-1b2c3d4e5f6a` | Lighting |
| Eye State | `49a36bb2-1c66-4e5c-8ff3-28e55a64beb3` | Face state |
| Mouth State | `f6a7b8c9-d0e1-4f5a-b1c2-3d4e5f6a7b8c` | Face state |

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

### Boop calibration and live ToF diagnostics (V4)

Optional READ / WRITE characteristic `63fd1f40-2748-4c99-9f24-5870b254bd01` on the main service.
Older builds may omit it. Read once when opening calibration and after commands.
While a capture is pending, poll this record at about 5 Hz for the result and median.
All multibyte fields are unsigned little-endian. This works even with motion bit 4 off.
Status 0 means the VL6180X is unavailable, including when an APDS9930 is fitted.

#### Boop telemetry (6 bytes)

Optional NOTIFY characteristic `edefd0f6-9848-48a3-bddf-e31a42a016f7` on the main service.
Each version 1 packet is exactly bytes 0–5 of the calibration record below. It contains
version, sensor status, raw millimeters, range error and adjusted proximity (u16 LE).
Subscribe only while the calibration panel is visible. Firmware targets 30 notifications
per second using the latest snapshot. The VL6180X targets a 30 ms period (~33.3 Hz) with a 20 ms maximum convergence time. Consecutive
notifications can contain the same sample. Do not count packets as distinct measurements.
If telemetry is absent or stops arriving, show live readings as unavailable. Do not poll for live data.
The calibration characteristic remains the only endpoint for settings and commands.

#### Read (20 bytes)

| Offset | Type | Meaning |
|---|---|---|
| 0 | u8 | Version 1 |
| 1 | u8 | 0 unavailable, 1 valid, 2 invalid range, 3 stale or waiting for first sample |
| 2 | u8 | Last raw range in mm, use only with status 1 |
| 3 | u8 | Range error from the upper nibble of RESULT__RANGE_STATUS. A distance ≥250 also gives status 2 |
| 4 | u16 | Adjusted proximity after five-sample median filtering, 0–1023 |
| 6 | u8 | Empty visor mm, default 200 |
| 7 | u8 | Touch mm, default 50 |
| 8 | u16 | Release threshold, default 80 |
| 10 | u16 | Activation threshold, default 150 |
| 12 | u16 | Full boop threshold, default 900 |
| 14 | u8 | Last command result. 0 OK, 1 capturing empty, 2 capturing touch, 3 invalid or unsupported, 4 insufficient samples, 5 NVS save failed |
| 15 | u8 | 1 calibrated, 0 factory mapping |
| 16 | u16 | Age of last completed sample in ms, capped at 65535. Before first sample this reports uptime |
| 18 | u8 | 1 preview or reset pending save, 0 otherwise |
| 19 | u8 | Captured median in mm. Use only on successful completion of a capture |

#### Write commands (hex)

| Bytes | Action |
|---|---|
| `01 01` | Capture empty visor for 2 seconds |
| `01 02` | Capture finger touching nose for 2 seconds |
| `01 03` | Save the current mapping and thresholds to NVS across reboots |
| `01 04` | Preview factory mapping and thresholds. Save separately to persist the reset |
| `01 05` + 8 bytes | Preview calibrated settings using the layout of read offsets 6–13 |

Read back the result after each write. Wait for each capture to finish before sending
another command, since a new write supersedes the capture. At least 10 valid samples
are required. Copy byte 19 into the corresponding draft field. Captures alone do
not change the mapping. With no valid empty return, enter an empty distance manually.
Use `0 ≤ touch ≤ empty − 5`, `empty ≤ 249` and `0 ≤ release < activation < full ≤ 1022`.
Malformed previews leave active settings intact. Preview survives disconnect until reboot or replacement.

For example, `01 05 2D 14 50 00 96 00 84 03` previews empty 45 mm, touch 20 mm,
release 80, activation 150 and full 900. Check for near-zero proximity with a clear
visor and a full boop on touch, then send `01 03`. Any nearby client can save settings
under the existing unpaired BLE policy.

Calibrated distance maps linearly from 0 at empty to 1022 at touch. A reading at least
5 mm closer than touch gives 1023 (angry). Factory mapping saturates at 1023 at 50 mm.
Approach starts above activation and completes at or above full. Release requires
100 ms at or below release. At five seconds of continuous activity the face resets
and waits for release. The APDS-only ten-second lockout does not apply to ToF.
Invalid samples give zero proximity. After 300 ms without a sample the reading goes
stale and the face resets. After a second without samples the sensor retries setup.
The OLED shows raw mm / adjusted proximity, ERR with a code, or STALE.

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

## Characteristic Summary by Hardware Version

### Available on Both V2 and V4
✅ Viseme
✅ Viseme Settings v2, Scales, Status v3 (3)
✅ Viseme scores
✅ Orientation v2 (reports unsupported on V2)
✅ Display FPS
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
🆕 Boop calibration and live ToF diagnostics (optional)
🆕 Boop telemetry (optional)
🆕 Fan Speed
🆕 Face Sizes (vector-face firmware)
🆕 Display effect, Lighting, Face state (grouped records, vector-face firmware 2.4+)

**Total Characteristics:**
- V2: 16 characteristics listed above as common to both; this repository builds V4 only. V2 firmware before 3.0
  keeps the 13 separate characteristics instead (29 in all) and has no grouped records.
- V4: 23 with ToF calibration and telemetry, 22 with calibration only, 21 on earlier 3.0 builds

---

## Revision History

| Version | Date | Changes |
|---------|------|---------|
| 1.0 | Initial | Original KMMX-Fursuit BLE specification (V2 hardware) |
| 2.0 | 2026-06 | Added V4 hardware support, fan control characteristics, hardware version documentation |
| 2.1 | 2026-07 | Added BLE-controlled slot machine game mode |
| 2.2 | 2026-12 | Added face sizes (eye, mouth and nose size, saved on the controller) |
| 2.3 | 2026-12 | Added Slot Machine Spin and Recenter commands; noise gate threshold may be 0 |
| 2.4 | 2026-12 | Added grouped records: Display effect, Lighting, Face state |
| 3.0 | 2026-12 | Removed the 13 characteristics grouped by Display effect, Lighting and Face state (breaking: older panels cannot pair); Lighting display brightness is a percent of full panel brightness |

Viseme session-only tuning revision: 2026-11-07. See protocol and compatibility above.
