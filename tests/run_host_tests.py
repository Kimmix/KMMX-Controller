"""Run firmware regressions with --compiler pointing to a host g++ executable."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser(__doc__)
parser.add_argument('--compiler', required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
env = dict(os.environ)
env['PATH'] = str(Path(args.compiler).resolve().parent) + os.pathsep + env.get('PATH', '')
with tempfile.TemporaryDirectory() as temporary:
    def run(name, sources, includes=()):
        executable = Path(temporary) / (name + '.exe')
        subprocess.run([args.compiler, '-std=c++17', *includes, *map(str, sources), '-o', str(executable)], check=True, env=env, cwd=root)
        subprocess.run([str(executable)], check=True, env=env)
        print(name + ' passed', flush=True)
    run('viseme_scores', ['tests/viseme_scores.cpp', 'src/Renderer/VisemeCore.cpp'])
    run('fan_pwm', ['tests/fan_pwm.cpp', 'src/Devices/Fan/Fan.cpp'], ['-Itests/host', '-Isrc'])
    run('visor', ['tests/visor.cpp', 'src/Devices/Proximity/Visor.cpp',
                  'src/Devices/Proximity/VL6180XSensor.cpp', 'src/Devices/Proximity/BaseProximitySensor.cpp'], ['-Itests/host', '-Isrc'])
    run('boop', ['tests/boop.cpp', 'src/Renderer/Boop.cpp'], ['-Itests/host', '-Isrc'])
    run('vector_raster', ['tests/vector_raster.cpp', 'src/Renderer/VectorRasterizer.cpp'], ['-Isrc'])
    run('vector_clip', ['tests/vector_clip.cpp', 'tests/clip_identity.cpp', 'src/Renderer/ClipPlayer.cpp', 'src/Renderer/VectorRasterizer.cpp'], ['-Itests/host', '-Isrc'])
    run('idle_rhythm', ['tests/idle_rhythm.cpp', 'src/Renderer/IdleRhythm.cpp'], ['-Isrc'])
    run('face_motion', ['tests/face_motion.cpp', 'src/Renderer/FaceMotion.cpp', 'src/Renderer/VectorRasterizer.cpp'], ['-Isrc'])
    run('grouped_records', ['tests/grouped_records.cpp'], ['-Isrc'])
    display = (root / 'src/Devices/LEDMatrixDisplay/Hub75DMA.cpp').read_text()
    constructor = display[display.index('    ready = matrix->begin()'):display.index('int Hub75DMA::getRefreshRate()')]
    queue = (root / 'src/KMMXController/ControllerControl.cpp').read_text()
    queue = queue[queue.index('bool KMMXController::queueControl('):]
    test = Path(temporary) / 'startup_queue.cpp'
    test.write_text(r"""
#include <cassert>
#include <atomic>
#include <deque>
struct SerialStub { void println(const char*) {} } Serial;
bool succeeds; int refresh, touches;
struct Matrix {
    int calculated_refresh_rate = refresh;
    bool begin() { return succeeds; }
    void setBrightness8(int) { ++touches; }
    void clearScreen() { ++touches; }
};
struct Hub75DMA {
    bool ready = false; Matrix storage; Matrix* matrix = &storage; int panelBrightness = 50;
    Hub75DMA() {
""" + constructor + r"""
};
int task = 2;
int xTaskGetCurrentTaskHandle() { return task; }
const int portMAX_DELAY = -1;
struct SensorData { int proximity = 0; };
struct KMMXController {
    using ControlHandler = void (KMMXController::*)(int);
    struct RenderCommand { ControlHandler handler; int value; SensorData sample; };
    int renderTaskHandle = 1;
    std::atomic<bool> renderRunning{false};
    std::deque<RenderCommand> commands;
    std::deque<RenderCommand>* commandQueue = &commands;
    bool queueControl(ControlHandler, int);
    int result = 0;
    void apply(int value) { result = result * 10 + value; }
};
int xQueueSend(std::deque<KMMXController::RenderCommand>* queue, const KMMXController::RenderCommand* command, int) {
    assert(queue->size() < 16); queue->push_back(*command); return 1;
}
""" + queue + r"""
int main() {
    for (int scenario = 0; scenario < 3; ++scenario) {
        succeeds = scenario != 0; refresh = scenario == 1 ? 0 : 120; touches = 0;
        Hub75DMA display;
        assert(display.ready == (scenario == 2));
        assert(touches == (scenario == 2 ? 2 : 0));
    }
    KMMXController controller;
    assert(controller.queueControl(&KMMXController::apply, 9));
    assert(controller.commands.empty());
    controller.renderRunning.store(true);
    for (int i = 0; i < 13; ++i) assert(controller.queueControl(&KMMXController::apply, 0));
    for (int value : {1, 2, 3}) assert(controller.queueControl(&KMMXController::apply, value));
    task = 1;
    assert(!controller.queueControl(&KMMXController::apply, 9));
    while (!controller.commands.empty()) {
        const auto command = controller.commands.front(); controller.commands.pop_front();
        (controller.*command.handler)(command.value);
    }
    assert(controller.result == 123);
}
""")
    run('startup_queue', [test])

    callbacks = (root / 'src/Network/BLE.cpp').read_text()
    callbacks = callbacks[callbacks.index('// Grouped records: a write is'):callbacks.index('class VisemeScoresCallbacks')]
    test = Path(temporary) / 'ble_records.cpp'
    test.write_text(r"""
#include <cassert>
#include <cstdint>
#include <vector>
#include "Network/GroupedRecords.h"
struct __FlashStringHelper;
#define F(value) reinterpret_cast<const __FlashStringHelper*>(value)
struct SerialStub { template<class T> void print(T) {} template<class T> void println(T) {} } Serial;
struct NimBLEConnInfo {};
using Bytes = std::vector<uint8_t>;
struct NimBLECharacteristic {
    Bytes value;
    Bytes getValue() { return value; }
    void setValue(const uint8_t* data, size_t size) { value.assign(data, data + size); }
};
struct NimBLECharacteristicCallbacks {
    virtual void onRead(NimBLECharacteristic*, NimBLEConnInfo&) = 0;
    virtual void onWrite(NimBLECharacteristic*, NimBLEConnInfo&) = 0;
};
struct Hub75DMA { static constexpr uint8_t ColorModeCount = 6; };
struct KMMXController {
    static constexpr uint8_t EyeStateCount = 14, MouthStateCount = 10;
    GroupedRecords::DisplayEffect effect{0, {1, 2, 3}, {4, 5, 6}, 7, 8, 0};
    GroupedRecords::Lighting lighting{50, 30, 20, {9, 9, 9}, {8, 8, 8}};
    GroupedRecords::FaceState face{0, 0};
    int applied = 0;
    GroupedRecords::DisplayEffect getDisplayEffect() { return effect; }
    void setDisplayEffect(const GroupedRecords::DisplayEffect& e) { effect = e; ++applied; }
    GroupedRecords::Lighting getLighting() { return lighting; }
    void setLighting(const GroupedRecords::Lighting& l) { lighting = l; ++applied; }
    void setFaceState(const GroupedRecords::FaceState& f) { face = f; ++applied; }
};
struct BLEManager { static BLEManager* instance; bool debugEnabled = false; KMMXController controller; } manager;
BLEManager* BLEManager::instance = &manager;
""" + callbacks + r"""
// A write leaves the readable value as the record in use: the payload if accepted, the previous record if not.
static void check(NimBLECharacteristicCallbacks& callbacks, const Bytes& initial, const Bytes& golden,
                  const std::vector<Bytes>& rejected) {
    NimBLEConnInfo info;
    NimBLECharacteristic characteristic;
    auto& controller = manager.controller;
    callbacks.onRead(&characteristic, info);
    if (!initial.empty()) assert(characteristic.value == initial);
    const Bytes before = characteristic.value;
    for (const auto& payload : rejected) {
        const int applied = controller.applied;
        characteristic.value = payload;
        callbacks.onWrite(&characteristic, info);
        assert(controller.applied == applied && characteristic.value == before);
    }
    characteristic.value = golden;
    const int applied = controller.applied;
    callbacks.onWrite(&characteristic, info);
    assert(controller.applied == applied + 1 && characteristic.value == golden);
    characteristic.value.clear();
    callbacks.onRead(&characteristic, info);
    assert(characteristic.value == golden);
}

int main() {
    DisplayEffectCallbacks effect;
    const Bytes effectGolden = {1, 1, 0xff, 0x44, 0x6c, 0x42, 0x76, 0xff, 0x80, 0xc8, 1};
    check(effect, {1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 0}, effectGolden,
          {{}, {1}, {2, 1, 0xff, 0x44, 0x6c, 0x42, 0x76, 0xff, 0x80, 0xc8, 1}, {1, 6, 0xff, 0x44, 0x6c, 0x42, 0x76, 0xff, 0x80, 0xc8, 1},
           {1, 1, 0xff, 0x44, 0x6c, 0x42, 0x76, 0xff, 0x80, 0xc8, 2}, {1, 1, 0xff, 0x44, 0x6c, 0x42, 0x76, 0xff, 0x80, 0xc8, 1, 0}});
    LightingCallbacks lighting;
    const Bytes lightingGolden = {1, 0x50, 0x0f, 0x0f, 0xff, 0x44, 0x6c, 0xf9, 0x82, 0x6c};
    check(lighting, {1, 50, 30, 20, 9, 9, 9, 8, 8, 8}, lightingGolden,
          {{1, 101, 15, 15, 0, 0, 0, 0, 0, 0}, {1, 80, 101, 15, 0, 0, 0, 0, 0, 0}, {1, 80, 15, 101, 0, 0, 0, 0, 0, 0},
           {0, 80, 15, 15, 0, 0, 0, 0, 0, 0}, {1, 80, 15, 15, 0, 0, 0, 0, 0}});
    FaceStateCallbacks face;
    check(face, {1, 0, 0}, {1, 2, 3}, {{1, 14, 0}, {1, 0, 10}, {0, 2, 3}, {1, 2}, {1, 2, 3, 4}});
    assert(manager.controller.face.eye == 2 && manager.controller.face.mouth == 3);
    check(face, {1, 2, 3}, {1, 13, 9}, {{1, 255, 9}});
}
""")
    run('ble_records', [test], ['-Isrc'])
