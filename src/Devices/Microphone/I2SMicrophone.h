#pragma once

#include <Arduino.h>
#include <driver/i2s_std.h>
#include "config.h"

class I2SMicrophone {
   private:
    i2s_chan_handle_t rxHandle = nullptr;
    bool enabled = false;

   public:
    I2SMicrophone();
    ~I2SMicrophone();
    bool init(uint32_t sampleRate, int samples);
    bool read(int32_t* buffer, int samples);
    bool start_i2s();
    void stop_i2s();
};
