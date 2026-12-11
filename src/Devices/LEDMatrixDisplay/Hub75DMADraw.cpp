#include "Hub75DMA.h"
#include "config.h"
#include "Renderer/GooglyEyeConfig.h"

void Hub75DMA::drawEyePupil(const uint8_t* bitmap, int x, int y) {
    colorEffects.setDrawingEye(true);
    drawBitmap(bitmap, googlyPupilWidth, googlyPupilHeight, googlyPupilOffsetX + x, googlyPupilOffsetY + y);
    colorEffects.setDrawingEye(false);
}

void Hub75DMA::drawNose(const FacePose& left, const FacePose& right) {
    if (!left.shape) return;
    const DrawnFeature drawn = drawSeamFeature(left, right, noseTarget, rightNoseTarget, noseOffsetX, noseOffsetY);
    if (drawn.bitmap) lastNose = drawn;
}

DrawnFeature Hub75DMA::drawSeamFeature(const FacePose& left, const FacePose& rightHalf, VectorTarget& target, VectorTarget& rightTarget,
                                       int offsetX, int offsetY) {
    // Mirror-symmetric: one raster, mirrored
    if (left.dx == 0 && left.rotate == 0 && samePose(left, rightHalf)) return drawFeature(left, target, offsetX, offsetY);

    // Each half in its own canvas, which runs on past the seam: the moved half may cross it.
    FacePose placed = left;
    placed.dx += offsetX;
    placed.dy += offsetY;
    FacePose right = rightHalf;
    right.dx = offsetX - rightHalf.dx;  // on screen the mirror flips both, so both halves move and turn the same way
    right.dy += offsetY;
    right.rotate = -rightHalf.rotate;
    DrawnFeature drawn, mirrored;
    drawn.bitmap = rasterizeWide(placed, target, drawn.box);
    mirrored.bitmap = rasterizeWide(right, rightTarget, mirrored.box);
    const RasterBox joined = VectorRasterizer::mergeMirrored(drawn.bitmap, drawn.box, mirrored.bitmap, mirrored.box, panelResX,
                                                             seamBuffer, sizeof(seamBuffer));
    drawBitmap(seamBuffer, joined.width, joined.height, joined.x, joined.y, leftSide);
    return drawn;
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

const uint8_t* Hub75DMA::rasterize(const FacePose& placed, VectorTarget& target, RasterBox& box, int canvasWidth) {
    if (target.valid && samePose(placed, target.drawn)) {
        box = target.box;
        return target.buffers[target.back ^ 1];
    }
#ifndef NDEBUG
    const uint32_t start = micros();
#endif
    uint8_t* buffer = target.buffers[target.back];
    if (!rasterizer.renderFitted(placed, buffer, canvasWidth, panelResY, box)) return nullptr;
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
    // Each eye placed on the panel; the right one in its own, mirrored canvas, where it moves and turns the other way.
    FacePose placed = left;
    placed.dx += eyeOffsetX;
    placed.dy += eyeOffsetY;
    FacePose right = rightEye;
    right.dx = eyeOffsetX - rightEye.dx;
    right.dy += eyeOffsetY;
    right.rotate = -rightEye.rotate;

    // How far each eye's middle has moved, for the effects that follow the eyes (the right one back to screen terms)
    const float middleX = eyeOffsetX + eyeWidth / 2.0f, middleY = eyeOffsetY + eyeHeight / 2.0f;
    float lx = eyeWidth / 2.0f, ly = eyeHeight / 2.0f, rx = lx, ry = ly;
    VectorRasterizer::transformPoint(placed, lx, ly);
    VectorRasterizer::transformPoint(right, rx, ry);
    lastEyeShift = {lx - middleX, middleX - rx, ly - middleY};
    colorEffects.setEyeShift(int(lroundf(lastEyeShift.leftX)), int(lroundf(lastEyeShift.rightX)), int(lroundf(lastEyeShift.y)));
    colorEffects.setDrawingEye(true);
    if (left.dx == 0 && left.rotate == 0 && samePose(left, rightEye)) {
        const DrawnFeature drawn = drawFeature(left, eyeTarget, eyeOffsetX, eyeOffsetY);  // one raster, mirrored
        if (drawn.bitmap) lastEye = drawn;
    } else {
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

void Hub75DMA::drawMouth(const FacePose& left, const FacePose& right) {
    if (!left.shape) return;
    const DrawnFeature drawn = drawSeamFeature(left, right, mouthTarget, rightMouthTarget, mouthOffsetX, mouthOffsetY);
    if (!drawn.bitmap) return;
    lastMouth = drawn;
    lastMouthPose = left;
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


