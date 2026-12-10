#include "Hub75DMA.h"
#include "config.h"
#include "Renderer/GooglyEyeConfig.h"

void Hub75DMA::drawEyePupil(const uint8_t* bitmap, int x, int y) {
    colorEffects.setDrawingEye(true);
    drawBitmap(bitmap, googlyPupilWidth, googlyPupilHeight, googlyPupilOffsetX + x, googlyPupilOffsetY + y);
    colorEffects.setDrawingEye(false);
}

void Hub75DMA::drawNose(const FacePose& frame) {
    if (!frame.shape) return;
    const DrawnFeature drawn = drawFeature(frame, noseTarget, noseOffsetX, noseOffsetY);
    if (drawn.bitmap) lastNose = drawn;
}

DrawnFeature Hub75DMA::drawFeature(const FacePose& frame, VectorTarget& target, int offsetX, int offsetY) {
    FacePose placed = frame;
    placed.dx += offsetX;
    placed.dy += offsetY;
    DrawnFeature drawn;
    drawn.bitmap = rasterize(placed, target, drawn.box);
    if (drawn.bitmap) drawBitmap(drawn.bitmap, drawn.box.width, drawn.box.height, drawn.box.x, drawn.box.y);
    return drawn;
}

const uint8_t* Hub75DMA::rasterize(const FacePose& placed, VectorTarget& target, RasterBox& box) {
    if (target.valid && samePose(placed, target.drawn)) {
        box = target.box;
        return target.buffers[target.back ^ 1];
    }
#ifndef NDEBUG
    const uint32_t start = micros();
#endif
    uint8_t* buffer = target.buffers[target.back];
    if (!rasterizer.renderFitted(placed, buffer, panelResX, panelResY, box)) return nullptr;
    target.back ^= 1;
    target.valid = true;
    target.drawn = placed;
    target.box = box;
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

void Hub75DMA::drawEyes(const FacePose& left, const FacePose& rightEye) {
    if (!left.shape) {
        lastEyeShift = EyeShift();
        colorEffects.setEyeShift(0, 0, 0);
        colorEffects.setDrawingEye(true);
        lastEye = {left.bitmap, {eyeOffsetX, eyeOffsetY, eyeWidth, eyeHeight}};
        drawBitmap(left.bitmap, eyeWidth, eyeHeight, eyeOffsetX, eyeOffsetY);
        colorEffects.setDrawingEye(false);
        return;
    }
    // On screen the right eye's own canvas is mirrored: its mirroredDx (toward the snout) moves it left.
    lastEyeShift = {left.dx + left.mirroredDx, rightEye.dx - rightEye.mirroredDx, left.dy};
    colorEffects.setEyeShift(int(lroundf(lastEyeShift.leftX)), int(lroundf(lastEyeShift.rightX)), int(lroundf(lastEyeShift.y)));
    colorEffects.setDrawingEye(true);
    if (left.dx == 0 && samePose(left, rightEye)) {
        const DrawnFeature drawn = drawFeature(left, eyeTarget, eyeOffsetX, eyeOffsetY);
        if (drawn.bitmap) lastEye = drawn;
    } else {
        // Looking sideways or winking: the mirrored eye has its own raster, with the opposite shift in its own canvas.
        FacePose placed = left;
        placed.dx += eyeOffsetX;
        placed.dy += eyeOffsetY;
        FacePose right = rightEye;
        right.dx = eyeOffsetX - rightEye.dx;
        right.dy += eyeOffsetY;
        DrawnFeature drawnLeft, mirrored;
        drawnLeft.bitmap = rasterize(placed, eyeTarget, drawnLeft.box);
        mirrored.bitmap = rasterize(right, rightEyeTarget, mirrored.box);
        if (!mirrored.bitmap) mirrored = drawnLeft;
        if (drawnLeft.bitmap) {
            lastEye = drawnLeft;
            drawBitmap(drawnLeft.bitmap, drawnLeft.box.width, drawnLeft.box.height, drawnLeft.box.x, drawnLeft.box.y, leftSide);
            drawBitmap(mirrored.bitmap, mirrored.box.width, mirrored.box.height, mirrored.box.x, mirrored.box.y, rightSide);
        }
    }
    colorEffects.setDrawingEye(false);
}

void Hub75DMA::drawMouth(const FacePose& frame) {
    if (!frame.shape) return;
    const DrawnFeature drawn = drawFeature(frame, mouthTarget, mouthOffsetX, mouthOffsetY);
    if (!drawn.bitmap) return;
    lastMouth = drawn;
    lastMouthPose = frame;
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


