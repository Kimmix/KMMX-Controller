#include "KMMXController.h"
#include <Preferences.h>

static constexpr uint8_t minFaceSize = 50, maxFaceSize = 200;

bool KMMXController::setFaceSizes(const uint8_t* bytes, size_t size, bool save) {
    if (size != FaceSizesSize) return false;
    for (size_t i = 0; i < size; ++i)
        if (bytes[i] < minFaceSize || bytes[i] > maxFaceSize) return false;
    uint8_t current[FaceSizesSize];
    getFaceSizes(current);
    if (memcmp(current, bytes, size) == 0) return true;  // a slider resending the same value: no flash write
    faceMotion.eyeSize = bytes[0] / 100.0f;
    faceMotion.mouthSize = bytes[1] / 100.0f;
    faceMotion.noseSize = bytes[2] / 100.0f;
    Preferences prefs;
    if (save && prefs.begin("face", false)) {
        prefs.putBytes("sizes", bytes, size);
        prefs.end();
    }
    return true;
}

void KMMXController::getFaceSizes(uint8_t* bytes) const {
    bytes[0] = uint8_t(faceMotion.eyeSize * 100 + 0.5f);
    bytes[1] = uint8_t(faceMotion.mouthSize * 100 + 0.5f);
    bytes[2] = uint8_t(faceMotion.noseSize * 100 + 0.5f);
}

void KMMXController::loadFaceSizes() {
    Preferences prefs;
    if (!prefs.begin("face", false)) return;
    uint8_t bytes[FaceSizesSize];
    if (prefs.getBytes("sizes", bytes, sizeof(bytes)) == sizeof(bytes)) setFaceSizes(bytes, sizeof(bytes), false);
    prefs.end();
}

// FPS Counter Access
float KMMXController::getFPS() const {
    return fpsCounter.getFPS();
}

int KMMXController::getTargetFPS() const {
    return fpsCounter.getTargetFPS();
}

// The user's setting, not the level a fade or a game cue is at: game mode reports the brightness it restores.
int KMMXController::getHornBrightness() {
    return slotHornWasEnabled ? slotHornBrightness : hornLED.getTargetBrightness();
}

void KMMXController::setHornBrightness(int i) {
    i = constrain(i, 0, 100);
    if (slotHornWasEnabled) {
        slotHornBrightness = i;  // game mode restores this after each cue and when it ends
        if (slotHornCueUntil || slotHornAnticipating || slotHornOutcome != SlotMachine::Outcome::NONE) return;  // a cue owns the horn
    }
    hornLED.setBrightness(i, 20);  // Set brightness with fade speed of 20 for faster response
}

// State control for BLE
// BLE value -> state; index 0 and out-of-range fall back to IDLE
static const EyeStateEnum eyeStates[] = {
    EyeStateEnum::IDLE, EyeStateEnum::GOOGLY, EyeStateEnum::HEART, EyeStateEnum::SMILE, EyeStateEnum::ANGRY,
    EyeStateEnum::SAD, EyeStateEnum::ARROW, EyeStateEnum::OEYE, EyeStateEnum::CRY, EyeStateEnum::DOUBTED,
    EyeStateEnum::ROUNDED, EyeStateEnum::SHARP, EyeStateEnum::GIGGLE, EyeStateEnum::UNIMPRESSED};
static const MouthStateEnum mouthStates[] = {
    MouthStateEnum::IDLE, MouthStateEnum::WAH, MouthStateEnum::EH, MouthStateEnum::POUT, MouthStateEnum::DROOLING,
    MouthStateEnum::ANGRY, MouthStateEnum::LOWER, MouthStateEnum::SHOCK, MouthStateEnum::SMALL, MouthStateEnum::WORRY};
static_assert(sizeof(eyeStates) / sizeof(eyeStates[0]) == KMMXController::EyeStateCount, "EyeStateCount");
static_assert(sizeof(mouthStates) / sizeof(mouthStates[0]) == KMMXController::MouthStateCount, "MouthStateCount");

void KMMXController::setEye(int i) {
    if (queueControl(&KMMXController::setEye, i)) return;
    const bool known = i > 0 && i < static_cast<int>(sizeof(eyeStates) / sizeof(eyeStates[0]));
    eyeState.setState(known ? eyeStates[i] : EyeStateEnum::IDLE, true, 0);  // Persistent, no timeout
    if (!known) eyeState.savePrevState(EyeStateEnum::IDLE);  // Reset restore point to IDLE for clean slate
}

void KMMXController::setMouth(int i) {
    if (queueControl(&KMMXController::setMouth, i)) return;
    const bool known = i > 0 && i < static_cast<int>(sizeof(mouthStates) / sizeof(mouthStates[0]));
    mouthState.setState(known ? mouthStates[i] : MouthStateEnum::IDLE, true, 0);  // Persistent, no timeout
    if (!known) mouthState.savePrevState(MouthStateEnum::IDLE);  // Reset restore point to IDLE for clean slate
}

void KMMXController::setViseme(int b) {
    if (queueControl(&KMMXController::setViseme, b)) return;
    if (b == 0) {
        mouthState.setState(MouthStateEnum::IDLE, true, 0);  // Persistent, no timeout
        mouthState.savePrevState(MouthStateEnum::IDLE);  // Reset restore point to IDLE for clean slate
    } else if (b == 1) {
        mouthState.setState(MouthStateEnum::TALKING, true, 0);  // Persistent, no timeout
    }
}

int KMMXController::getViseme() {
    return mouthState.getState() == MouthStateEnum::TALKING;
}

// System Control
void KMMXController::reboot() {
    Serial.println("Rebooting device...");
    delay(100);  // Give time for serial message to be sent
    ESP.restart();
}

// Fan Control
#if HAS_FAN_CONTROL
void KMMXController::setFanSpeed(int speed) {
    fan.setSpeed(speed);
}

int KMMXController::getFanSpeed() {
    return fan.getSpeed();
}
#endif

// Grouped records travel to the render task as one command, so all their fields change between the same two frames.
template<typename Record>
void KMMXController::queueRecord(RecordHandler handler, const Record& record) {
    static_assert(sizeof(Record) <= GroupedRecords::MaxSize, "record does not fit a render command");
    RenderCommand command{};
    command.record = handler;
    memcpy(command.bytes, &record, sizeof(record));
    if (!renderRunning.load() || xTaskGetCurrentTaskHandle() == renderTaskHandle) {  // no render task: apply directly
        (this->*handler)(command.bytes);
        return;
    }
    command.ticket = ++recordTicket;
    xQueueSend(commandQueue, &command, portMAX_DELAY);
    // Wait for the next frame boundary (renderFrameMs), so a read right after the write returns what is shown.
    while (int32_t(recordsApplied.load() - command.ticket) < 0 &&
           xSemaphoreTake(recordApplied, pdMS_TO_TICKS(100)) == pdTRUE) {
    }
}

template<typename Record>
static Record recordFrom(const uint8_t* bytes) {
    Record record;
    memcpy(&record, bytes, sizeof(record));
    return record;
}

void KMMXController::setDisplayEffect(const GroupedRecords::DisplayEffect& effect) {
    queueRecord(&KMMXController::applyDisplayEffect, effect);
}

// Both colours always come from the record: colour 1 is the gradient top and the dual spiral/circle colour.
void KMMXController::applyDisplayEffect(const uint8_t* bytes) {
    const auto effect = recordFrom<GroupedRecords::DisplayEffect>(bytes);
    const uint8_t* first = effect.color1;
    const uint8_t* second = effect.color2;
    display.setColorMode(effect.colorMode);
    display.setGradientColors(first[0], first[1], first[2], second[0], second[1], second[2]);
    display.setDualSpiralColor(first[0], first[1], first[2]);
    display.setDualCircleColor(first[0], first[1], first[2]);
    display.setEffectThickness(effect.thickness);
    display.setEffectSpeed(effect.speed);
    display.setEffectDirectionInverted(effect.direction);
}

GroupedRecords::DisplayEffect KMMXController::getDisplayEffect() {
    GroupedRecords::DisplayEffect effect;
    effect.colorMode = display.getColorMode();
    display.getGradientTopColor(effect.color1[0], effect.color1[1], effect.color1[2]);
    display.getGradientBottomColor(effect.color2[0], effect.color2[1], effect.color2[2]);
    effect.thickness = display.getEffectThickness();
    effect.speed = display.getEffectSpeed();
    effect.direction = display.getEffectDirectionInverted();
    return effect;
}

void KMMXController::setLighting(const GroupedRecords::Lighting& lighting) {
    queueRecord(&KMMXController::applyLighting, lighting);
}

void KMMXController::applyLighting(const uint8_t* bytes) {
    const auto lighting = recordFrom<GroupedRecords::Lighting>(bytes);
    const uint8_t* background = lighting.cheekBackground;
    const uint8_t* fade = lighting.cheekFade;
    display.setBrightnessValue(GroupedRecords::percentToDrive(lighting.display));  // 100% is full panel brightness
    setHornBrightness(lighting.horn);  // on the render task this applies directly, game mode included
    cheekPanel.setBrightness(GroupedRecords::percentToDrive(lighting.cheek));
    cheekPanel.setBackgroundColorRGB(background[0], background[1], background[2]);
    cheekPanel.setFadeColorRGB(fade[0], fade[1], fade[2]);
}

static void unpackRgb(uint32_t color, uint8_t* rgb) {
    rgb[0] = uint8_t(color >> 16);
    rgb[1] = uint8_t(color >> 8);
    rgb[2] = uint8_t(color);
}

GroupedRecords::Lighting KMMXController::getLighting() {
    GroupedRecords::Lighting lighting;
    lighting.display = GroupedRecords::driveToPercent(uint8_t(constrain(display.getBrightnessValue(), 0, 255)));  // boot level 255 reads as 100
    lighting.horn = uint8_t(getHornBrightness());
    lighting.cheek = GroupedRecords::driveToPercent(cheekPanel.getBrightness());
    unpackRgb(cheekPanel.getBackgroundColor(), lighting.cheekBackground);
    unpackRgb(cheekPanel.getFadeColor(), lighting.cheekFade);
    return lighting;
}

void KMMXController::setFaceState(const GroupedRecords::FaceState& face) {
    queueRecord(&KMMXController::applyFaceState, face);
}

// Exactly an Eye State write then a Mouth State write, with no frame drawn between them.
void KMMXController::applyFaceState(const uint8_t* bytes) {
    const auto face = recordFrom<GroupedRecords::FaceState>(bytes);
    setEye(face.eye);
    setMouth(face.mouth);
}

bool KMMXController::queueControl(ControlHandler handler, int value) {
    if (xTaskGetCurrentTaskHandle() == renderTaskHandle) return false;
    if (renderRunning.load()) {
        const RenderCommand command{handler, value, {}};
        xQueueSend(commandQueue, &command, portMAX_DELAY);
    }
    return true;
}
