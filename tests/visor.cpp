#include "Devices/Proximity/VL6180XSensor.h"
#include "Devices/Proximity/Visor.h"
#include <Preferences.h>
#include <cassert>

unsigned long clockMs;
unsigned long millis() { return clockMs; }
int main() {
    uint8_t b[20];
    auto command = [&](uint8_t op) {
        uint8_t msg[] = {1,op};
        Visor::write(msg, sizeof(msg));
        Visor::read(b);
    };
    command(1);
    assert(b[1] == 0 && b[14] == 3);
    Visor::begin();
    command(1);
    assert(b[14] == 1);
    for (int i=0; i<67; ++i) {
        Visor::sample(i < 30 ? 1 : 45, 0, 45);
        clockMs += 30;
    }
    Visor::read(b);
    assert(b[14] == 0 && b[19] == 45 && b[6] == 200);
    command(2);
    clockMs += 2000;
    Visor::read(b);
    assert(b[1] == 3 && b[14] == 4);
    uint8_t apply[] = {1,5,45,20,80,0,150,0,132,3};
    Visor::write(apply, sizeof(apply));
    Visor::sample(20,0,20);
    Visor::read(b);
    assert(b[4] == 254 && b[5] == 3 && b[15] && b[18]);
    assert(Visor::snapshot().settings.mapDistance(45,true) == 0);
    assert(Visor::snapshot().settings.mapDistance(15,true) == 1023);
    apply[3] = 41;
    Visor::write(apply,sizeof(apply));
    Visor::read(b);
    assert(b[14] == 3 && b[7] == 20);
    Preferences::fail = true;
    command(3);
    assert(b[14] == 5 && b[18]);
    Preferences::fail = false;
    command(3);
    assert(!b[18]);
    command(4);
    assert(!b[15] && b[6] == 200);
    Visor::begin();
    assert(Visor::snapshot().settings.empty == 45);
    Visor::sample(0,7,0);
    assert(Visor::snapshot().status == 2 && Visor::snapshot().proximity == 0);
    Visor::sample(20,0,20);
    clockMs += 300;
    assert(Visor::snapshot().status == 3 && Visor::snapshot().proximity == 0);

    VL6180XSensor device;
    assert(device.setup());
    assert(VL6180X::periodMs == 30 && VL6180X::convergenceMs == 20);
    uint16_t value;
    VL6180X::irq = 4;
    VL6180X::distance = 20;
    device.read(&value);
    assert(value == 1022);
    clockMs += 300;
    device.read(&value);
    assert(value == 0 && VL6180X::starts == 1);
    VL6180X::model = 0;
    clockMs += 700;
    device.read(&value);
    assert(!device.isInitialized());
    VL6180X::model = 0xb4;
    clockMs += 1000;
    device.read(&value);
    assert(device.isInitialized() && VL6180X::starts == 2);
    VL6180X::irq = 4;
    VL6180X::distance = 45;
    device.read(&value);
    assert(value == 0 && Visor::snapshot().settings.empty == 45);
}
