#include <Arduino.h>
#include "KMMXController/KMMXController.h"
#include "Network/BLE.h"

// Built in setup(), not as globals: device constructors touch Serial and
// peripherals, which aren't safe to use during static initialization.
KMMXController* controller = nullptr;
BLEManager* bleManager = nullptr;

void setup() {
    #ifndef DISABLE_SERIAL_LOGGING
    Serial.begin(115200);
    delay(100); // Give serial time to initialize
    #endif

    static KMMXController controllerInstance;
    controller = &controllerInstance;
    bleManager = &BLEManager::getInstance(controllerInstance);

    controller->setupSensors();
    controller->loadFaceSizes();
    bleManager->setup();
}

void loop() {
    controller->update();
    bleManager->update();
}
