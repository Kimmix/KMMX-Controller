#include "Hub75DMA.h"
#include "config.h"
#include "Renderer/GooglyEyeConfig.h"

void Hub75DMA::drawEyePupil(const uint8_t* bitmap, int x, int y) {
    drawBitmap(bitmap, googlyPupilWidth, googlyPupilHeight, googlyPupilOffsetX + x, googlyPupilOffsetY + y);
}

void Hub75DMA::drawNose(const FacePose& frame) {
    if (!frame.shape) return;
    // Into the taller nose canvas (noseMargin spare rows above and below), so it can move up and down.
    FacePose padded = frame;
    padded.dy += noseMargin;
    const uint8_t* bitmap = rasterize(padded, noseTarget, noseWidth, noseCanvasHeight);
    if (!bitmap) return;
    lastNoseBitmap = bitmap;
    drawBitmap(bitmap, noseWidth, noseCanvasHeight, noseOffsetX, noseOffsetY - noseMargin);
}

const uint8_t* Hub75DMA::rasterize(const FacePose& frame, VectorTarget& target, int width, int height) {
    if (target.valid && samePose(frame, target.drawn)) return target.buffers[target.back ^ 1];
#ifndef NDEBUG
    const uint32_t start = micros();
#endif
    uint8_t* buffer = target.buffers[target.back];
    if (!rasterizer.render(frame, buffer, width, height)) return nullptr;
    target.back ^= 1;
    target.valid = true;
    target.drawn = frame;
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

void Hub75DMA::drawEye(const FacePose& frame) {
    if (frame.shape) {
        const uint8_t* bitmap = rasterize(frame, eyeTarget, eyeWidth, eyeHeight);
        if (!bitmap) return;
        lastEyeBitmap = bitmap;
        if (frame.dx == 0) {
            drawBitmap(bitmap, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY);
            return;
        }
        // Looking sideways: the mirrored eye needs the opposite shift in its own coordinates.
        FacePose right = frame;
        right.dx = -frame.dx;
        const uint8_t* rightBitmap = rasterize(right, rightEyeTarget, eyeWidth, eyeHeight);
        drawBitmap(bitmap, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY, leftSide);
        drawBitmap(rightBitmap ? rightBitmap : bitmap, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY, rightSide);
        return;
    }
    lastEyeBitmap = frame.bitmap;  // Track last drawn eye bitmap
    drawBitmap(frame.bitmap, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY);
}

void Hub75DMA::drawMouth(const FacePose& frame) {
    if (frame.shape) {
        const uint8_t* bitmap = rasterize(frame, mouthTarget, mouthWidth, mouthHeight);
        if (!bitmap) return;
        lastMouthBitmap = bitmap;
        lastMouthPose = frame;
        drawBitmap(bitmap, mouthWidth, mouthHeight, mouthOffsetX, mouthOffsetY);
        return;
    }
    lastMouthBitmap = frame.bitmap;  // Track last drawn mouth bitmap
    drawBitmap(frame.bitmap, mouthWidth, mouthHeight, mouthOffsetX, mouthOffsetY);
}

void Hub75DMA::drawBitmap(const uint8_t* bitmap, int imageWidth, int imageHeight, int offsetX, int offsetY, uint8_t sides) {
    if (!ready || bitmap == nullptr) return;
    const int mirrorBaseX = -offsetX + panelWidth;
    const int screenWidth = panelWidth * 2;

    for (int i = 0; i < imageHeight; i++) {
        const int row = offsetY + i;
        const uint8_t* rowPtr = bitmap + i * imageWidth;

        // Apply glitch effects (combined getter for efficiency)
        int rowShift, verticalJitter;
        getGlitchEffects(row, rowShift, verticalJitter);
        const int adjustedRow = row + verticalJitter;

        if (adjustedRow < 0 || adjustedRow >= panelHeight) continue;

        for (int j = 0; j < imageWidth; j++) {
            const uint8_t pixel = pgm_read_byte(rowPtr + j);
            if (pixel <= minimumPixelBrightness) continue;

            uint8_t r, g, b;
            const int colLeft = offsetX + j + rowShift;
            const int colRight = mirrorBaseX + (panelWidth - 1 - j) + rowShift;

            if ((sides & leftSide) && colLeft >= 0 && colLeft < screenWidth) {
                getColorMap(pixel, row, colLeft, r, g, b);
                matrix->drawPixelRGB888(colLeft, adjustedRow, r, g, b);
            }

            if ((sides & rightSide) && colRight >= 0 && colRight < screenWidth) {
                getColorMap(pixel, row, colRight, r, g, b);
                matrix->drawPixelRGB888(colRight, adjustedRow, r, g, b);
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


