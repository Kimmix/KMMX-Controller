#include "SSD1306.h"
#include <cstring>

SSD1306::SSD1306() {
    u8g2 = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
}

SSD1306::~SSD1306() {
    if (u8g2) {
        delete u8g2;
        u8g2 = nullptr;
    }
}

bool SSD1306::setup() {
    if (!u8g2) {
        return false;
    }

    // Initialize display
    u8g2->begin();

    // Clear the display; the panel and sentBuffer now both hold a blank screen
    u8g2->clearBuffer();
    u8g2->sendBuffer();
    memset(sentBuffer, 0, sizeof(sentBuffer));

    // Set default font
    u8g2->setFont(u8g2_font_ncenB08_tr);

    return true;
}

void SSD1306::clear() {
    if (!u8g2) return;
    u8g2->clearBuffer();
}

void SSD1306::update() {
    if (!u8g2) return;

    uint8_t* buffer = u8g2->getBufferPtr();
    const uint8_t tileCols = u8g2->getBufferTileWidth();
    const uint8_t tileRows = u8g2->getBufferTileHeight();
    if (static_cast<size_t>(tileCols) * tileRows * 8 != BUFFER_SIZE) {
        u8g2->sendBuffer();
        return;
    }

    // Buffer layout: one row of tiles per 8-pixel page, 8 bytes per tile.
    // Send each run of changed tiles in a row with one updateDisplayArea() call.
    for (uint8_t ty = 0; ty < tileRows; ++ty) {
        uint8_t* row = buffer + ty * tileCols * 8;
        uint8_t* sentRow = sentBuffer + ty * tileCols * 8;
        uint8_t tx = 0;
        while (tx < tileCols) {
            if (memcmp(row + tx * 8, sentRow + tx * 8, 8) == 0) {
                ++tx;
                continue;
            }
            const uint8_t start = tx;
            while (tx < tileCols && memcmp(row + tx * 8, sentRow + tx * 8, 8) != 0) ++tx;
            u8g2->updateDisplayArea(start, ty, tx - start, 1);
        }
        memcpy(sentRow, row, tileCols * 8);
    }
}

void SSD1306::drawText(int16_t x, int16_t y, const char* text) {
    if (!u8g2) return;
    u8g2->drawStr(x, y, text);
}

void SSD1306::setFont(const uint8_t* font) {
    if (!u8g2) return;
    u8g2->setFont(font);
}

void SSD1306::drawBox(int16_t x, int16_t y, int16_t w, int16_t h) {
    if (!u8g2) return;
    u8g2->drawBox(x, y, w, h);
}

void SSD1306::drawFrame(int16_t x, int16_t y, int16_t w, int16_t h) {
    if (!u8g2) return;
    u8g2->drawFrame(x, y, w, h);
}

void SSD1306::drawBitmap(int16_t x, int16_t y, const uint8_t* bitmap, int16_t w, int16_t h) {
    if (!bitmap) return;

    // Draw grayscale bitmap pixel by pixel
    for (int16_t row = 0; row < h; row++) {
        for (int16_t col = 0; col < w; col++) {
            uint8_t pixel = pgm_read_byte(bitmap + row * w + col);
            // Only draw if pixel is bright enough (binary threshold for monochrome display)
            if (pixel > 127) {  // Threshold at 50% brightness
                u8g2->drawPixel(x + col, y + row);
            }
        }
    }
}
