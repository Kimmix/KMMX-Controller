#include "KMMXController.h"
#include "Network/BLE.h"
#include "MotionDetectionConfig.h"

void KMMXController::update() {
    const bool onRenderTask = renderTaskHandle && xTaskGetCurrentTaskHandle() == renderTaskHandle;
    // An OLED I2C flush can block up to ~44ms (full redraw; usually only a few changed tiles),
    // so it runs on the loop task (core 1), never the render task.
    // It only reads render state (pointers/enums, finished face buffers), so a stale or torn preview is the worst case.
    if (oledInitialized && !onRenderTask) updateOLED();
    if (renderTaskHandle && !onRenderTask) return;
    statusLED.update();
    updateSlotMachineCheeks();
    if (!slotMachine.isEnabled()) cheekPanel.update();
    updateSlotMachineHorn();
    hornLED.update();
    const bool gameActive = slotMachine.isEnabled();
    if (gameActive != slotMachineWasEnabled) {
        boop.reset();
        if (isSleeping) resetIdleTime();
        else {
            stillTime = 0;
            motionCounter = 0;
        }
        slotMachineWasEnabled = gameActive;
    }
    if (boopInitialized) {
        const uint16_t proximity = getSensorData().proximity;
        slotMachine.update(proximity);
        if (proximity < boopMinThreshold) boopLockedOut = false;
        if (renderRunning.load() && !gameActive && enableBoopDetection && !boopLockedOut) handleBoop();
    }
}

void KMMXController::renderTask(void* parameter) {
    KMMXController* ctrl = static_cast<KMMXController*>(parameter);

    int refreshRate = ctrl->display.getRefreshRate();
    ctrl->renderRunning.store(true);

    // Initialize FPS counter with target rate
    ctrl->fpsCounter.setTargetFPS(refreshRate);

    ctrl->idleRhythm.seed(esp_random());
    TickType_t lastWake = xTaskGetTickCount();
    while (true) {
        RenderCommand command;
        for (unsigned count = 0; count < commandCapacity && xQueueReceive(ctrl->commandQueue, &command, 0) == pdTRUE; ++count) {
            if (command.record) {
                // A grouped record changes all its fields here, between frames, so no frame mixes old and new
                (ctrl->*command.record)(command.bytes);
                ctrl->recordsApplied.store(command.ticket);
                xSemaphoreGive(ctrl->recordApplied);
            } else if (command.handler) (ctrl->*command.handler)(command.value);
            else ctrl->acceptSensor(command.sample);
        }
        ctrl->update();
        // Flip buffer to display the previously rendered frame. Since HUB75 3.1.1 this
        // blocks until DMA has shown the new buffer, so the back buffer is safe to draw
        // into right away. Any extra wait here costs a whole panel refresh per frame.
        ctrl->display.flipDMABuffer();

        // Now render the next frame to the back buffer
        ctrl->display.clearScreen();
        ctrl->display.updateColorEffectsFrame();  // Update cached time once per frame
        ctrl->display.updateGlitch();  // Update glitch effect state
        if (ctrl->slotMachine.isEnabled()) {
            ctrl->slotMachine.render();
        } else {
            const EyeStateEnum eyes = ctrl->eyeState.getState();
            ctrl->idleRhythm.update(millis(), ctrl->isSleeping, eyes == EyeStateEnum::IDLE || eyes == EyeStateEnum::BLINK);
            // One move for the whole face, before any of it draws, so the eyes, nose and mouth move in step
            ctrl->faceMotion.breathe(ctrl->idleRhythm.breath());
            ctrl->faceMotion.update(ctrl->currentSensor, millis());
            ctrl->mouthState.update();
            ctrl->noseState.setApproach(ctrl->eyeState.boopCloseness());
            ctrl->noseState.update();  // after the mouth: it follows the mouth's top edge
            ctrl->eyeState.update();
            ctrl->fxState.update();
        }

        // Update FPS counter
        ctrl->fpsCounter.update();

        // Cap all modes to renderFrameMs; uncapped it flickers.
        // DelayUntil paces from a fixed schedule so render time doesn't stretch the frame.
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(renderFrameMs));
    }
}
