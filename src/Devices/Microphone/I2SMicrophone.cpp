#include "I2SMicrophone.h"

I2SMicrophone::I2SMicrophone() {}

I2SMicrophone::~I2SMicrophone() {
    stop_i2s();
}

bool I2SMicrophone::init(uint32_t sampleRate, int samples) {
    if (rxHandle) return start_i2s();

    i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_PORT, I2S_ROLE_MASTER);
    chanCfg.dma_desc_num = 8;
    chanCfg.dma_frame_num = samples;
    chanCfg.intr_priority = 1;

    esp_err_t err = i2s_new_channel(&chanCfg, nullptr, &rxHandle);
    if (err != ESP_OK) {
        Serial.printf("Failed to create I2S channel: %s\n", esp_err_to_name(err));
        rxHandle = nullptr;
        return false;
    }

    i2s_std_config_t stdCfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sampleRate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = (gpio_num_t)I2S_SCK,
            .ws = (gpio_num_t)I2S_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = (gpio_num_t)I2S_SD,
            .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false},
        },
    };
    // Mic L/R pin selects the slot; the legacy driver used ONLY_LEFT.
    stdCfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

    err = i2s_channel_init_std_mode(rxHandle, &stdCfg);
    if (err != ESP_OK) {
        Serial.printf("Failed to init I2S std mode: %s\n", esp_err_to_name(err));
        i2s_del_channel(rxHandle);
        rxHandle = nullptr;
        return false;
    }

    if (start_i2s()) return true;
    stop_i2s();
    return false;
}

bool I2SMicrophone::read(int32_t* buffer, int samples) {
    if (!enabled) return false;
    size_t bytesRead = 0;
    esp_err_t err = i2s_channel_read(rxHandle, buffer, samples * sizeof(int32_t), &bytesRead, 100);
    return err == ESP_OK && bytesRead == samples * sizeof(int32_t);
}

bool I2SMicrophone::start_i2s() {
    if (!rxHandle) return false;
    if (enabled) return true;
    enabled = i2s_channel_enable(rxHandle) == ESP_OK;
    return enabled;
}

void I2SMicrophone::stop_i2s() {
    if (!rxHandle) return;
    if (enabled) i2s_channel_disable(rxHandle);
    i2s_del_channel(rxHandle);
    rxHandle = nullptr;
    enabled = false;
}
