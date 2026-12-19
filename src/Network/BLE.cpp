#include "Devices/Proximity/Visor.h"
#include "BLE.h"
#include <Arduino.h>
#include <atomic>
#include <set>
#include "config.h"
#include "BLE_UUIDs.h"
#include "GroupedRecords.h"
#include "firmware_git.h"

BLEManager* BLEManager::instance = nullptr;

// Constants for BLE advertising
static constexpr uint16_t BLE_ADV_MIN_INTERVAL = 0x20;      // 20ms (0x20 * 0.625ms)
static constexpr uint16_t BLE_ADV_MAX_INTERVAL = 0x40;      // 40ms (0x40 * 0.625ms)
static constexpr uint16_t BLE_APPEARANCE_DISPLAY = 0x03C0;  // Generic Display
// No pairing: any nearby client can write (accepted risk, avoids passkey prompts and stale bonded GATT caches).
static constexpr uint32_t BLE_RW = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE;
static constexpr uint32_t BLE_WRITE = NIMBLE_PROPERTY::WRITE;

// Manufacturer data stored in flash memory (PROGMEM)
static const uint8_t BLE_MFG_DATA[] PROGMEM = {
    0xFF, 0xFF,          // Company ID (0xFFFF = custom/test)
    'K', 'M', 'M', 'X',  // KMMX identifier
    0x01, 0x00           // Version 1.0
};

// The NimBLE host serializes subscribe/disconnect callbacks. Only the flag
// crosses tasks to the Arduino loop, which sends once for all subscribers.
class BoopTelemetryCallbacks : public NimBLECharacteristicCallbacks {
    std::set<uint16_t> subscribers;
public:
    std::atomic<bool> enabled{false};

    void remove(uint16_t handle) {
        subscribers.erase(handle);
        enabled = !subscribers.empty();
    }

    void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t flags) override {
        if (flags & 1) {
            subscribers.insert(info.getConnHandle());
            enabled = true;
        } else {
            remove(info.getConnHandle());
        }
    }
};
static BoopTelemetryCallbacks boopCallbacks;

// Simplified Server Callbacks - directly implement logic
class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
        pServer->updateConnParams(connInfo.getConnHandle(), 12, 24, 0, 100);
        if (BLEManager::instance && BLEManager::instance->debugEnabled) {
            Serial.println(F("[BLE] Client connected"));
        }
    }

    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
        boopCallbacks.remove(connInfo.getConnHandle());
        if (BLEManager::instance && BLEManager::instance->debugEnabled) {
            Serial.print(F("[BLE] Client disconnected, reason: "));
            Serial.println(reason);
        }
    }
};

static bool readByte(NimBLECharacteristic* characteristic, uint8_t& value) {
    const auto data = characteristic->getValue();
    if (data.length() != 1) return false;
    value = data[0];
    return true;
}

using ByteWriteHandler = void (*)(KMMXController&, uint8_t);
using ByteValidator = bool (*)(uint8_t);
using ByteGetter = uint8_t (*)(KMMXController&);  // live value for reads; nullptr = write-only

static bool validAnyByte(uint8_t) { return true; }
static bool validBoolean(uint8_t value) { return value <= 1; }
static bool validNonZero(uint8_t value) { return value != 0; }

static void setVisemeState(KMMXController& controller, uint8_t value) { controller.setViseme(value); }
static void rebootController(KMMXController& controller, uint8_t) { controller.reboot(); }
static void setSlotMachineEnabled(KMMXController& controller, uint8_t value) { controller.setSlotMachineEnabled(value); }
static void triggerGlitch(KMMXController& controller, uint8_t value) { controller.triggerGlitch(value); }
static void spinSlotMachine(KMMXController& controller, uint8_t) { controller.spinSlotMachine(); }
static void recenterOrientation(KMMXController& controller, uint8_t) { controller.recenterOrientation(); }
static void setMotionFlags(KMMXController& controller, uint8_t value) { controller.setMotionEnableFlags(value); }
static void setTapSensitivity(KMMXController& controller, uint8_t value) { controller.setTapSensitivity(value); }
static void setGlitchIntensity(KMMXController& controller, uint8_t value) { controller.setGlitchIntensity(value); }

#if HAS_FAN_CONTROL
static void setFanSpeed(KMMXController& controller, uint8_t value) { controller.setFanSpeed(value); }
#endif

class ByteWriteCallbacks : public NimBLECharacteristicCallbacks {
   public:
    ByteWriteCallbacks(const __FlashStringHelper* label, ByteWriteHandler handler, ByteGetter getter, ByteValidator validator = validAnyByte, bool hex = false)
        : label(label), handler(handler), getter(getter), validator(validator), hex(hex) {}

    void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        if (!getter || !BLEManager::instance) return;
        const uint8_t value = getter(BLEManager::instance->controller);
        pCharacteristic->setValue(&value, 1);
    }

    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        if (!BLEManager::instance) return;
        uint8_t value;
        if (!readByte(pCharacteristic, value)) return;
        if (!validator(value)) return;
        if (BLEManager::instance->debugEnabled) {
            Serial.print(label);
            if (hex) Serial.println(value, HEX);
            else Serial.println(value);
        }
        handler(BLEManager::instance->controller, value);
    }

   private:
    const __FlashStringHelper* label;
    ByteWriteHandler handler;
    ByteGetter getter;
    ByteValidator validator;
    bool hex;
};

class VisorCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* c, NimBLEConnInfo&) override {
        uint8_t bytes[20];
        Visor::read(bytes);
        c->setValue(bytes, sizeof(bytes));
    }
    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        const auto value = c->getValue();
        Visor::write(value.data(), value.size());
        onRead(c, info);
    }
};
class VisemeSettingsCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        uint8_t bytes[LipSync::SettingsSize];
        BLEManager::instance->controller.viseme().readSettings(bytes);
        characteristic->setValue(bytes, sizeof(bytes));
    }
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        const auto value = characteristic->getValue();
        BLEManager::instance->controller.viseme().writeSettings(value.data(), value.size());
        onRead(characteristic, info); // Never leave a rejected payload as the readable value.
    }
};
class OrientationCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        uint8_t bytes[Orientation::PacketSize];
        Orientation::encode(BLEManager::instance->controller.getOrientation(), bytes);
        characteristic->setValue(bytes, sizeof(bytes));
    }
};

class VisemeStatusCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        uint8_t bytes[LipSync::StatusSize];
        BLEManager::instance->controller.viseme().readStatus(bytes);
        characteristic->setValue(bytes, sizeof(bytes));
    }
};

class VisemeScalesCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        const auto scales = BLEManager::instance->controller.viseme().readScales();
        characteristic->setValue(scales.data(), scales.size());
    }
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        const auto value = characteristic->getValue();
        BLEManager::instance->controller.viseme().writeScales(value.data(), value.size());
        onRead(characteristic, info);
    }
};
class FaceSizesCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        uint8_t bytes[KMMXController::FaceSizesSize];
        BLEManager::instance->controller.getFaceSizes(bytes);
        characteristic->setValue(bytes, sizeof(bytes));
    }
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        const auto value = characteristic->getValue();
        BLEManager::instance->controller.setFaceSizes(value.data(), value.size());
        onRead(characteristic, info);  // Never leave a rejected payload as the readable value.
    }
};

// Grouped records: a write is the whole record or nothing; READ always returns the values in use.

// Face state reads back the last eye and mouth written (gestures and lip sync do not change them).
// Touched only on the NimBLE host task.
static uint8_t eyeStateValue = 0, mouthStateValue = 0;

static void logRecord(const __FlashStringHelper* label, bool accepted) {
    if (!BLEManager::instance->debugEnabled) return;
    Serial.print(label);
    Serial.println(accepted ? F("applied") : F("rejected"));
}

class DisplayEffectCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        uint8_t bytes[GroupedRecords::DisplayEffectSize];
        GroupedRecords::encode(BLEManager::instance->controller.getDisplayEffect(), bytes);
        characteristic->setValue(bytes, sizeof(bytes));
    }
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        const auto value = characteristic->getValue();
        GroupedRecords::DisplayEffect effect;
        const bool accepted = GroupedRecords::decode(value.data(), value.size(), Hub75DMA::ColorModeCount, effect);
        if (accepted) BLEManager::instance->controller.setDisplayEffect(effect);
        logRecord(F("[BLE] Display effect: "), accepted);
        onRead(characteristic, info);  // Never leave a rejected payload as the readable value.
    }
};

class LightingCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        uint8_t bytes[GroupedRecords::LightingSize];
        GroupedRecords::encode(BLEManager::instance->controller.getLighting(), bytes);
        characteristic->setValue(bytes, sizeof(bytes));
    }
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        const auto value = characteristic->getValue();
        GroupedRecords::Lighting lighting;
        const bool accepted = GroupedRecords::decode(value.data(), value.size(), lighting);
        if (accepted) BLEManager::instance->controller.setLighting(lighting);
        logRecord(F("[BLE] Lighting: "), accepted);
        onRead(characteristic, info);
    }
};

class FaceStateCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        uint8_t bytes[GroupedRecords::FaceStateSize];
        GroupedRecords::encode(GroupedRecords::FaceState{eyeStateValue, mouthStateValue}, bytes);
        characteristic->setValue(bytes, sizeof(bytes));
    }
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        const auto value = characteristic->getValue();
        GroupedRecords::FaceState face;
        const bool accepted = GroupedRecords::decode(value.data(), value.size(),
            KMMXController::EyeStateCount, KMMXController::MouthStateCount, face);
        if (accepted) {
            eyeStateValue = face.eye;
            mouthStateValue = face.mouth;
            BLEManager::instance->controller.setFaceState(face);
        }
        logRecord(F("[BLE] Face state: "), accepted);
        onRead(characteristic, info);
    }
};

class VisemeScoresCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
        const auto status = BLEManager::instance->controller.viseme().snapshot().status;
        characteristic->setValue(status.scoreWeights, sizeof(status.scoreWeights));
    }
};

BLEManager& BLEManager::getInstance(KMMXController& ctrl) {
    if (!instance) {
        instance = new BLEManager(ctrl);
    }
    return *instance;
}

BLEManager::BLEManager(KMMXController& ctrl) : controller(ctrl),
                                               pServer(nullptr),
                                               pService(nullptr)
{
}

void BLEManager::setup() {
#ifndef NDEBUG
    Orientation::checkPacket();
#endif
    Serial.println(F("Booting BLE..."));

    // Initialize NimBLE with device name
    NimBLEDevice::init(BLE_DEVICE_NAME);

    // Set power level for better range
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);  // +9dBm

    // Create BLE Server
    pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(new ServerCallbacks());
    pServer->advertiseOnDisconnect(true);  // Automatically restart advertising on disconnect

    // Create BLE Service
    pService = pServer->createService(BLE_SERVICE_UUID);
    pService->createCharacteristic(BLE_VISOR_UUID, BLE_RW)->setCallbacks(new VisorCallbacks());

    pService->createCharacteristic(BLE_FIRMWARE_GIT_COMMIT_UUID, NIMBLE_PROPERTY::READ)
        ->setValue(reinterpret_cast<const uint8_t*>(FIRMWARE_GIT_COMMIT), sizeof(FIRMWARE_GIT_COMMIT) - 1);

    // Create characteristics with Read & Write properties
    auto* visemeCharacteristic = pService->createCharacteristic(
        BLE_VISEME_CHARACTERISTIC_UUID,
        BLE_RW);

    auto* rebootCharacteristic = pService->createCharacteristic(
        BLE_REBOOT_CHARACTERISTIC_UUID,
        BLE_WRITE);

    auto* slotMachineEnableCharacteristic = pService->createCharacteristic(
        BLE_SLOT_MACHINE_ENABLE_CHARACTERISTIC_UUID,
        BLE_RW);

    auto* glitchTriggerCharacteristic = pService->createCharacteristic(
        BLE_GLITCH_TRIGGER_CHARACTERISTIC_UUID,
        BLE_WRITE);

    pService->createCharacteristic(BLE_SLOT_MACHINE_SPIN_UUID, BLE_WRITE)
        ->setCallbacks(new ByteWriteCallbacks(F("[BLE] Slot Machine spin: "), spinSlotMachine, nullptr, validNonZero));
    pService->createCharacteristic(BLE_ORIENTATION_RECENTER_UUID, BLE_WRITE)
        ->setCallbacks(new ByteWriteCallbacks(F("[BLE] Recenter: "), recenterOrientation, nullptr, validNonZero));

    auto* motionEnableFlagsCharacteristic = pService->createCharacteristic(
        BLE_MOTION_ENABLE_FLAGS_CHARACTERISTIC_UUID,
        BLE_RW);

    auto* tapSensitivityCharacteristic = pService->createCharacteristic(
        BLE_TAP_SENSITIVITY_CHARACTERISTIC_UUID,
        BLE_RW);

    auto* glitchIntensityCharacteristic = pService->createCharacteristic(
        BLE_GLITCH_INTENSITY_CHARACTERISTIC_UUID,
        BLE_RW);

    // Fan Control Characteristics
    #if HAS_FAN_CONTROL
    auto* fanSpeedCharacteristic = pService->createCharacteristic(
        BLE_FAN_SPEED_CHARACTERISTIC_UUID,
        BLE_RW);
    #endif

    auto* visemeSettings = pService->createCharacteristic(BLE_VISEME_SETTINGS_UUID, BLE_RW);
    visemeStatus = pService->createCharacteristic(BLE_VISEME_STATUS_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    visemeSettings->setCallbacks(new VisemeSettingsCallbacks());
    visemeStatus->setCallbacks(new VisemeStatusCallbacks());
    pService->createCharacteristic(BLE_VISEME_SCALES_UUID, BLE_RW)
        ->setCallbacks(new VisemeScalesCallbacks());
    pService->createCharacteristic(BLE_FACE_SIZES_UUID, BLE_RW)->setCallbacks(new FaceSizesCallbacks());
    pService->createCharacteristic(BLE_DISPLAY_EFFECT_UUID, BLE_RW)->setCallbacks(new DisplayEffectCallbacks());
    pService->createCharacteristic(BLE_LIGHTING_UUID, BLE_RW)->setCallbacks(new LightingCallbacks());
    pService->createCharacteristic(BLE_FACE_STATE_UUID, BLE_RW)->setCallbacks(new FaceStateCallbacks());
    visemeScores = pService->createCharacteristic(BLE_VISEME_SCORES_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    visemeScores->setCallbacks(new VisemeScoresCallbacks());
    orientationStatus = pService->createCharacteristic(BLE_ORIENTATION_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY, Orientation::PacketSize);
    orientationStatus->setCallbacks(new OrientationCallbacks());
    uint8_t orientationBytes[Orientation::PacketSize];
    Orientation::encode(controller.getOrientation(), orientationBytes);
    orientationStatus->setValue(orientationBytes, sizeof(orientationBytes));
    displayFps = pService->createCharacteristic(BLE_DISPLAY_FPS_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY, 2);
    uint8_t fpsBytes[2];
    encodeFps(fpsBytes);
    displayFps->setValue(fpsBytes, sizeof(fpsBytes));
    boopTelemetry = pService->createCharacteristic(BLE_BOOP_TELEMETRY_UUID, NIMBLE_PROPERTY::NOTIFY, 6);
    boopTelemetry->setCallbacks(&boopCallbacks);
    uint8_t settingsBytes[LipSync::SettingsSize];
    controller.viseme().readSettings(settingsBytes);
    visemeSettings->setValue(settingsBytes, sizeof(settingsBytes));

    // Set default values for each characteristic
    uint8_t visemeValue = controller.getViseme();
    visemeCharacteristic->setValue(&visemeValue, 1);

    uint8_t slotMachineValue = controller.getSlotMachineEnabled();
    slotMachineEnableCharacteristic->setValue(&slotMachineValue, 1);

    // Set motion detection & glitch control default values
    uint8_t motionFlags = controller.getMotionEnableFlags();
    motionEnableFlagsCharacteristic->setValue(&motionFlags, 1);

    uint8_t tapSens = controller.getTapSensitivity();
    tapSensitivityCharacteristic->setValue(&tapSens, 1);

    uint8_t glitchInt = controller.getGlitchIntensity();
    glitchIntensityCharacteristic->setValue(&glitchInt, 1);

    // Set fan control default values
    #if HAS_FAN_CONTROL
    uint8_t fanSpeed = controller.getFanSpeed();
    fanSpeedCharacteristic->setValue(&fanSpeed, 1);
    #endif

    // Set callbacks for each characteristic (simple, direct callbacks)
    visemeCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Viseme: "), setVisemeState, [](KMMXController& c) -> uint8_t { return c.getViseme(); }, validBoolean));
    rebootCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Reboot requested: "), rebootController, nullptr, validNonZero));
    slotMachineEnableCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Slot Machine: "), setSlotMachineEnabled, [](KMMXController& c) -> uint8_t { return c.getSlotMachineEnabled(); }, validBoolean));
    glitchTriggerCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Glitch Trigger: "), triggerGlitch, nullptr));
    motionEnableFlagsCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Motion Enable Flags: 0x"), setMotionFlags, [](KMMXController& c) -> uint8_t { return c.getMotionEnableFlags(); }, validAnyByte, true));
    tapSensitivityCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Tap Sensitivity: "), setTapSensitivity, [](KMMXController& c) -> uint8_t { return c.getTapSensitivity(); }));
    glitchIntensityCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Glitch Intensity: "), setGlitchIntensity, [](KMMXController& c) -> uint8_t { return c.getGlitchIntensity(); }));

    // Set fan control callbacks
    #if HAS_FAN_CONTROL
    fanSpeedCharacteristic->setCallbacks(new ByteWriteCallbacks(F("[BLE] Fan Speed: "), setFanSpeed, [](KMMXController& c) -> uint8_t { return c.getFanSpeed(); }));
    #endif

    // Start the server (this automatically starts all services)
    pServer->start();

    // Configure advertising
    NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();

    // Create advertising data with manufacturer info and appearance
    NimBLEAdvertisementData advData;
    advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);  // General discoverable, BR/EDR not supported
    advData.setCompleteServices(BLEUUID(BLE_SERVICE_UUID));
    advData.setAppearance(BLE_APPEARANCE_DISPLAY);

    // Add manufacturer data from flash memory
    uint8_t mfgDataBuffer[sizeof(BLE_MFG_DATA)];
    memcpy_P(mfgDataBuffer, BLE_MFG_DATA, sizeof(BLE_MFG_DATA));
    advData.setManufacturerData(std::string((char*)mfgDataBuffer, sizeof(mfgDataBuffer)));

    // Create scan response data with device name
    NimBLEAdvertisementData scanResponseData;
    scanResponseData.setName(BLE_DEVICE_NAME);

    pAdvertising->setAdvertisementData(advData);
    pAdvertising->setScanResponseData(scanResponseData);
    pAdvertising->setMinInterval(BLE_ADV_MIN_INTERVAL);
    pAdvertising->setMaxInterval(BLE_ADV_MAX_INTERVAL);

    // Start advertising
    if (pAdvertising->start()) {
        Serial.println(F("Bluetooth® device active, waiting for connections..."));
    } else {
        Serial.println(F("Failed to start advertising!"));
    }
}

// [measured FPS, target FPS], each rounded and clamped to 0-255.
void BLEManager::encodeFps(uint8_t bytes[2]) const {
    bytes[0] = static_cast<uint8_t>(constrain(lroundf(controller.getFPS()), 0L, 255L));
    bytes[1] = static_cast<uint8_t>(constrain(controller.getTargetFPS(), 0, 255));
}

bool BLEManager::isConnected() const {
    return pServer && pServer->getConnectedCount() > 0;
}

void BLEManager::update() {
    if (boopTelemetry && boopCallbacks.enabled) {
        // Fractional milliseconds carry over for 30 Hz. Skip missed frames
        // after loop stalls and reuse the latest 30 ms sensor snapshot.
        const uint32_t now = millis();
        boopPhase += (now - lastBoopTick) * 30u;
        lastBoopTick = now;
        if (boopPhase >= 1000) {
            boopPhase %= 1000;
            uint8_t record[20];
            Visor::read(record);
            boopTelemetry->notify(record, 6); // v1 calibration prefix
        }
    }
    if (isConnected() && visemeScores && millis() - lastScoresNotify >= 100) {
        const auto status = controller.viseme().snapshot().status;
        visemeScores->notify(status.scoreWeights, sizeof(status.scoreWeights));
        lastScoresNotify = millis();
    }
    if (isConnected() && orientationStatus && millis() - lastOrientationNotify >= 100) {
        uint8_t bytes[Orientation::PacketSize];
        Orientation::encode(controller.getOrientation(), bytes);
        orientationStatus->setValue(bytes, sizeof(bytes));
        orientationStatus->notify(); // NimBLE dispatches the stored value only to subscribers.
        lastOrientationNotify = millis();
    }
    if (isConnected() && displayFps && millis() - lastFpsNotify >= 250) {
        uint8_t bytes[2];
        encodeFps(bytes);
        displayFps->setValue(bytes, sizeof(bytes));
        displayFps->notify(); // NimBLE dispatches the stored value only to subscribers.
        lastFpsNotify = millis();
    }
    if (isConnected() && visemeStatus) {
        uint8_t bytes[LipSync::StatusSize];
        controller.viseme().readStatus(bytes);
        const bool transition = memcmp(bytes, lastVisemeStatus, 5) != 0 ||
            bytes[9] != lastVisemeStatus[9] || bytes[12] != lastVisemeStatus[12] ||
            memcmp(bytes + 14, lastVisemeStatus + 14, 2) != 0;
        if (transition || millis() - lastVisemeNotify >= 100) {
            visemeStatus->setValue(bytes, sizeof(bytes));
            visemeStatus->notify();
            memcpy(lastVisemeStatus, bytes, sizeof(bytes));
            lastVisemeNotify = millis();
        }
    }
}
