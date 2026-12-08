#include "Hub75DMA.h"
#include "config.h"
#include "Renderer/GooglyEyeConfig.h"

void Hub75DMA::drawFullscreen(const uint8_t* bitmap) {
    drawBitmap(bitmap, panelWidth, panelHeight, 0, 0);
}

void Hub75DMA::drawEyePupil(const uint8_t* bitmap, int x, int y) {
    drawBitmap(bitmap, googlyPupilWidth, googlyPupilHeight, googlyPupilOffsetX + x, googlyPupilOffsetY + y);
}

void Hub75DMA::drawNose(const uint8_t* bitmap) {
    drawBitmap(bitmap, noseWidth, noseHeight, noseOffsetX, noseOffsetY);
}

const uint8_t* Hub75DMA::rasterize(const AnimFrame& frame, VectorTarget& target, int width, int height) {
    if (frame.shape == target.shape && frame.pose == target.pose) return target.buffers[target.back ^ 1];
#ifndef NDEBUG
    const uint32_t start = micros();
#endif
    uint8_t* buffer = target.buffers[target.back];
    if (!rasterizer.render(*frame.shape, frame.pose, buffer, width, height)) return nullptr;
    target.back ^= 1;
    target.shape = frame.shape;
    target.pose = frame.pose;
#ifndef NDEBUG
    const uint32_t spent = micros() - start;
    rasterMicros += spent;
    if (spent > rasterMaxMicros) rasterMaxMicros = spent;
    ++rasterCount;
    if ((long)(millis() - rasterReportAt) >= 0) {
        if (rasterCount) Serial.printf("Vector raster: %u poses, avg %u us, max %u us\n", (unsigned)rasterCount, (unsigned)(rasterMicros / rasterCount), (unsigned)rasterMaxMicros);
        rasterMicros = rasterMaxMicros = rasterCount = 0;
        rasterReportAt = millis() + 5000;
    }
#endif
    return buffer;
}

void Hub75DMA::drawEye(const AnimFrame& frame) {
    if (frame.shape) {
        const uint8_t* bitmap = rasterize(frame, eyeTarget, eyeWidth, eyeHeight);
        if (!bitmap) return;
        lastEyeBitmap = bitmap;
        drawBitmap(bitmap, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY);
        return;
    }
    lastEyeBitmap = frame.nearest();  // Track last drawn eye bitmap
    drawBitmap(frame, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY);
}

void Hub75DMA::drawEye(const uint8_t* bitmapL, const uint8_t* bitmapR) {
    lastEyeBitmap = bitmapL;  // Track left eye bitmap (for mirroring)
    drawBitmap(bitmapL, bitmapR, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY);
}

void Hub75DMA::drawMouth(const AnimFrame& frame) {
    if (frame.shape) {
        const uint8_t* bitmap = rasterize(frame, mouthTarget, mouthWidth, mouthHeight);
        if (!bitmap) return;
        lastMouthBitmap = bitmap;
        drawBitmap(bitmap, mouthWidth, mouthHeight, mouthOffsetX, mouthOffsetY);
        return;
    }
    lastMouthBitmap = frame.nearest();  // Track last drawn mouth bitmap
    drawBitmap(frame, mouthWidth, mouthHeight, mouthOffsetX, mouthOffsetY);
}

void Hub75DMA::drawBitmap(const uint8_t* bitmap, int imageWidth, int imageHeight, int offsetX, int offsetY) {
    drawBitmap(AnimFrame(bitmap), imageWidth, imageHeight, offsetX, offsetY);
}

void Hub75DMA::drawBitmap(const AnimFrame& frame, int imageWidth, int imageHeight, int offsetX, int offsetY) {
    if (!ready || frame.a == nullptr) return;
    const int mirrorBaseX = -offsetX + panelWidth;
    const int screenWidth = panelWidth * 2;
    // Blend only when the frame holds two different bitmaps; otherwise read one bitmap as before.
    const bool blend = frame.mix != 0 && frame.b != nullptr && frame.b != frame.a;
    const uint16_t mixB = frame.mix;
    const uint16_t mixA = 255 - mixB;

    for (int i = 0; i < imageHeight; i++) {
        const int row = offsetY + i;
        const uint8_t* rowPtr = frame.a + i * imageWidth;
        const uint8_t* rowPtrB = blend ? frame.b + i * imageWidth : rowPtr;

        // Apply glitch effects (combined getter for efficiency)
        int rowShift, verticalJitter;
        getGlitchEffects(row, rowShift, verticalJitter);
        const int adjustedRow = row + verticalJitter;

        if (adjustedRow < 0 || adjustedRow >= panelHeight) continue;

        for (int j = 0; j < imageWidth; j++) {
            uint8_t pixel = pgm_read_byte(rowPtr + j);
            if (blend) {
                // Blend before the brightness floor so an edge fades smoothly between the two frames.
                pixel = (pixel * mixA + pgm_read_byte(rowPtrB + j) * mixB + 127) / 255;
            }
            if (pixel <= minimumPixelBrightness) continue;

            uint8_t r, g, b;
            const int colLeft = offsetX + j + rowShift;
            const int colRight = mirrorBaseX + (panelWidth - 1 - j) + rowShift;

            if (colLeft >= 0 && colLeft < screenWidth) {
                getColorMap(pixel, row, colLeft, r, g, b);
                matrix->drawPixelRGB888(colLeft, adjustedRow, r, g, b);
            }

            if (colRight >= 0 && colRight < screenWidth) {
                getColorMap(pixel, row, colRight, r, g, b);
                matrix->drawPixelRGB888(colRight, adjustedRow, r, g, b);
            }
        }
    }
}

void Hub75DMA::drawBitmap(const uint8_t* bitmapL, const uint8_t* bitmapR, int imageWidth, int imageHeight, int offsetX, int offsetY) {
    if (!ready) return;
    const int mirrorBaseX = -offsetX + panelWidth;
    const int screenWidth = panelWidth * 2;

    for (int i = 0; i < imageHeight; i++) {
        const int row = offsetY + i;
        const uint8_t* rowPtrL = bitmapL + i * imageWidth;
        const uint8_t* rowPtrR = bitmapR + i * imageWidth;

        // Apply glitch effects (combined getter for efficiency)
        int rowShift, verticalJitter;
        getGlitchEffects(row, rowShift, verticalJitter);
        const int adjustedRow = row + verticalJitter;

        if (adjustedRow < 0 || adjustedRow >= panelHeight) continue;

        for (int j = 0; j < imageWidth; j++) {
            const uint8_t pixelL = pgm_read_byte(rowPtrL + j);
            const uint8_t pixelR = pgm_read_byte(rowPtrR + j);
            uint8_t r, g, b;

            if (pixelL > minimumPixelBrightness) {
                const int colLeft = offsetX + j + rowShift;
                if (colLeft >= 0 && colLeft < screenWidth) {
                    getColorMap(pixelL, row, colLeft, r, g, b);
                    matrix->drawPixelRGB888(colLeft, adjustedRow, r, g, b);
                }
            }

            if (pixelR > minimumPixelBrightness) {
                const int colRight = mirrorBaseX + (panelWidth - 1 - j) + rowShift;
                if (colRight >= 0 && colRight < screenWidth) {
                    getColorMap(pixelR, row, colRight, r, g, b);
                    matrix->drawPixelRGB888(colRight, adjustedRow, r, g, b);
                }
            }
        }
    }
}

void Hub75DMA::drawBitmap(const uint8_t* bitmap, int imageWidth, int imageHeight, int offsetX, int offsetY, uint8_t r, uint8_t g, uint8_t b) {
    if (!ready) return;
    for (int i = 0; i < imageHeight; i++) {
        const int row = offsetY + i;
        const uint8_t* rowPtr = bitmap + i * imageWidth;

        for (int j = 0; j < imageWidth; j++) {
            const uint8_t pixel = pgm_read_byte(rowPtr + j);
            if (pixel > minimumPixelBrightness) {
                matrix->drawPixelRGB888(offsetX + j, row, r, g, b);
            }
        }
    }
}


