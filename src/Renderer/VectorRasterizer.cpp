#include "VectorRasterizer.h"
#include <math.h>
#include <string.h>

// The rasterizer runs every frame on the render task: keep it in IRAM so it doesn't wait on flash cache misses.
#if defined(ESP_PLATFORM)
#include <esp_attr.h>
#define RASTER_HOT IRAM_ATTR
#else
#define RASTER_HOT
#endif

// 1 / x for x > 0, without a division: the ESP32-S3 has no hardware divide, and the software one runs from
// flash. A bit-trick estimate refined by three Newton steps is good to ~1e-7, far below what 8-bit coverage shows.
static inline float recip(float x) {
    union { float f; uint32_t i; } u = {x};
    u.i = 0x7EF311C7u - u.i;
    float r = u.f;
    r = r * (2 - x * r);
    r = r * (2 - x * r);
    r = r * (2 - x * r);
    return r;
}

RASTER_HOT bool VectorRasterizer::sample(const VectorClip& clip, float pose, float* out, float keep) {
    if (clip.topology == nullptr || clip.keys == nullptr || clip.keyCount == 0) return false;
    if (clip.topology->anchorCount > maxAnchors) return false;

    // The two keys around the pose and how far between them it is; past an end, the end segment extended.
    const VectorKey* a = &clip.keys[0];
    const VectorKey* b = a;
    for (uint8_t k = 0; k + 1 < clip.keyCount; ++k) {
        a = &clip.keys[k];
        b = &clip.keys[k + 1];
        if (pose <= b->frame) break;
    }
    float t = a == b ? 0 : (pose - a->frame) / float(b->frame - a->frame);
    const bool first = a == &clip.keys[0], last = b == &clip.keys[clip.keyCount - 1];
    if (t < 0) t = first ? (t < -maxOvershoot ? -maxOvershoot : t) : 0;
    if (t > 1) t = last ? (t > 1 + maxOvershoot ? 1 + maxOvershoot : t) : 1;

    // Interpolate every value once, in pixels (each anchor is read by two segments).
    const float scale = 1.0f / vectorUnitsPerPixel;
    const int16_t* pa = a->points;
    const int16_t* pb = b->points;
    const int count = clip.topology->anchorCount * 6;
    const float ta = (1 - t) * scale, tb = t * scale;
    if (keep <= 0) {
        if (t == 0) for (int i = 0; i < count; ++i) out[i] = pa[i] * scale;
        else for (int i = 0; i < count; ++i) out[i] = pa[i] * ta + pb[i] * tb;
    } else {
        const float mix = 1 - keep;
        for (int i = 0; i < count; ++i) out[i] = (pa[i] * ta + pb[i] * tb) * mix + out[i] * keep;
    }
    return true;
}

RASTER_HOT bool VectorRasterizer::render(const FacePose& pose, uint8_t* out, int w, int h) {
    if (w <= 0 || h <= 0 || w > maxWidth || h > maxHeight) return false;
    if (!prepare(pose)) return false;
    width = w;
    height = h;
    fill(out);
    return true;
}

RASTER_HOT bool VectorRasterizer::renderFitted(const FacePose& pose, uint8_t* out, int canvasWidth, int canvasHeight, RasterBox& box) {
    if (canvasWidth <= 0 || canvasHeight <= 0) return false;
    if (!prepare(pose)) return false;
    const int count = topology->anchorCount * 6;
    // Plain compares: fminf/fmaxf are library calls (from flash on the ESP32) and would cost more than the raster.
    float minX = points[0], maxX = points[0], minY = points[1], maxY = points[1];
    for (int i = 2; i < count; i += 2) {
        const float x = points[i], y = points[i + 1];
        if (x < minX) minX = x;
        if (x > maxX) maxX = x;
        if (y < minY) minY = y;
        if (y > maxY) maxY = y;
    }
    // Clamped to the canvas before converting (no int overflow far off it); then int() truncation is floor for
    // these non-negative values, and ceil is one more where it truncated.
    if (minX < 0) minX = 0;
    if (minY < 0) minY = 0;
    if (maxX > canvasWidth) maxX = float(canvasWidth);
    if (maxY > canvasHeight) maxY = float(canvasHeight);
    const int x0 = int(minX), y0 = int(minY);
    int x1 = int(maxX), y1 = int(maxY);
    if (float(x1) < maxX) ++x1;
    if (float(y1) < maxY) ++y1;
    if (x1 - x0 > maxWidth) x1 = x0 + maxWidth;  // the canvas may be any size; the box is what is rasterized
    if (y1 - y0 > maxHeight) y1 = y0 + maxHeight;
    box = RasterBox();
    if (x1 <= x0 || y1 <= y0) return true;
    if (x0 || y0) {
        for (int i = 0; i < count; i += 2) {
            points[i] -= x0;
            points[i + 1] -= y0;
        }
    }
    width = x1 - x0;
    height = y1 - y0;
    fill(out);
    box = {x0, y0, width, height};
    return true;
}

RASTER_HOT bool VectorRasterizer::prepare(const FacePose& pose) {
    if (pose.shape == nullptr) return false;
    const VectorClip& clip = *pose.shape;
    if (clip.topology == nullptr || clip.topology->anchorCount > maxAnchors) return false;
    topology = clip.topology;
    const int count = topology->anchorCount * 6;

    // The pose's points, blended with the fading shape, then moved and scaled as a whole (affine: curves stay exact).
    const float keep = pose.from ? pose.fromWeight : 0;
    if (keep > 0) memcpy(points, pose.from, sizeof(float) * count);
    if (!sample(clip, pose.pose, points, keep > 1 ? 1 : keep)) return false;
    if (pose.moved() && pose.rotate == 0) {
        const float ox = pose.pivotX - pose.pivotX * pose.scaleX + pose.dx + pose.mirroredDx;
        const float oy = pose.pivotY - pose.pivotY * pose.scaleY + pose.dy;
        for (int i = 0; i < count; i += 2) {
            const float x = points[i];
            points[i] = x * pose.scaleX + ox;
            points[i + 1] = points[i + 1] * pose.scaleY + oy + pose.skewY * (x - pose.pivotX);
        }
    } else if (pose.moved()) {
        // Once per pose, not per point: sinf/cosf run from flash on the ESP32.
        const float sine = sinf(pose.rotate), cosine = cosf(pose.rotate);
        const float px = pose.pivotX, py = pose.pivotY;
        const float tx = px + pose.dx + pose.mirroredDx, ty = py + pose.dy;
        for (int i = 0; i < count; i += 2) {
            const float rx = (points[i] - px) * pose.scaleX;
            const float ry = (points[i + 1] - py) * pose.scaleY + pose.skewY * (points[i] - px);
            points[i] = tx + cosine * rx - sine * ry;
            points[i + 1] = ty + sine * rx + cosine * ry;
        }
    }
    return true;
}

RASTER_HOT void VectorRasterizer::fill(uint8_t* out) {
    memset(cells, 0, sizeof(int32_t) * stride * height);

    const float* anchor = points;
    for (uint8_t c = 0; c < topology->contourCount; ++c) {
        const int n = topology->contourSizes[c];
        for (int i = 0; i < n; ++i) {
            const float* p = anchor + i * 6;
            const float* q = anchor + (i + 1 == n ? 0 : (i + 1) * 6);
            // p: anchor, p[4..5]: its outgoing handle; q[2..3]: the next anchor's incoming handle
            if (p[4] == p[0] && p[5] == p[1] && q[2] == q[0] && q[3] == q[1]) line(p[0], p[1], q[0], q[1]);
            else cubic(p[0], p[1], p[4], p[5], q[2], q[3], q[0], q[1]);
        }
        anchor += n * 6;
    }

    // Sizes in locals: writes through the uint8_t output may alias any member, which would force reloads.
    const int rows = height, columns = width;
    for (int y = 0; y < rows; ++y) {
        const int32_t* row = cells + y * stride;
        uint8_t* dst = out + y * columns;
        int32_t sum = 0;
        for (int x = 0; x < columns; ++x) {
            sum += row[x];
            const int32_t coverage = ((sum < 0 ? -sum : sum) + 128) >> 8;
            dst[x] = coverage > 255 ? 255 : uint8_t(coverage);
        }
    }
}

RASTER_HOT void VectorRasterizer::cubic(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
    // Wang's formula: segments needed to keep a flattened cubic within `flatness` of the curve.
    const float ddx = fmaxf(fabsf(x0 - 2 * x1 + x2), fabsf(x1 - 2 * x2 + x3));
    const float ddy = fmaxf(fabsf(y0 - 2 * y1 + y2), fabsf(y1 - 2 * y2 + y3));
    int segments = int(ceilf(sqrtf(0.75f / flatness * sqrtf(ddx * ddx + ddy * ddy))));
    if (segments < 1) segments = 1;
    if (segments > 32) segments = 32;

    // Forward differences: the curve stepped in equal parameter steps with additions only.
    const float s = 1.0f / segments, s2 = s * s, s3 = s2 * s;
    const float ax = -x0 + 3 * (x1 - x2) + x3, ay = -y0 + 3 * (y1 - y2) + y3;
    const float bx = 3 * (x0 - 2 * x1 + x2), by = 3 * (y0 - 2 * y1 + y2);
    const float cx = 3 * (x1 - x0), cy = 3 * (y1 - y0);
    float dx = ax * s3 + bx * s2 + cx * s, dy = ay * s3 + by * s2 + cy * s;
    float ddx2 = 6 * ax * s3 + 2 * bx * s2, ddy2 = 6 * ay * s3 + 2 * by * s2;
    const float dddx = 6 * ax * s3, dddy = 6 * ay * s3;

    float px = x0, py = y0;
    for (int i = 1; i < segments; ++i) {
        const float x = px + dx, y = py + dy;
        line(px, py, x, y);
        px = x;
        py = y;
        dx += ddx2;
        dy += ddy2;
        ddx2 += dddx;
        ddy2 += dddy;
    }
    line(px, py, x3, y3);  // end exactly on the anchor, whatever the rounding
}

RASTER_HOT void VectorRasterizer::line(float x0, float y0, float x1, float y1) {
    if (y0 == y1) return;
    // Split where the line crosses the left or right edge, so each part lies on one side and clamping
    // x to the canvas below is exact (a part off the left edge becomes a vertical line at x = 0).
    const float right = float(width);
    if ((x0 < 0 && x1 > 0) || (x0 > 0 && x1 < 0)) {
        const float ym = y0 + (y1 - y0) * (0 - x0) / (x1 - x0);
        line(x0, y0, 0, ym);
        line(0, ym, x1, y1);
        return;
    }
    if ((x0 < right && x1 > right) || (x0 > right && x1 < right)) {
        const float ym = y0 + (y1 - y0) * (right - x0) / (x1 - x0);
        line(x0, y0, right, ym);
        line(right, ym, x1, y1);
        return;
    }

    float dir = 1;
    if (y0 > y1) {
        float s = x0; x0 = x1; x1 = s;
        s = y0; y0 = y1; y1 = s;
        dir = -1;
    }
    if (y1 <= 0 || y0 >= height) return;
    const float run = x1 - x0, rise = y1 - y0;  // rise > 0
    const float dxdy = run * recip(rise);
    if (y0 < 0) {
        x0 -= y0 * dxdy;
        y0 = 0;
    }
    if (y1 > height) y1 = float(height);

    // A part off the canvas is vertical at its edge; otherwise the line crosses |dxdy| px per row.
    const bool outside = (x0 <= 0 && x1 <= 0) || (x0 >= right && x1 >= right);
    const float rowsPerPx = (outside || run == 0) ? 0 : rise * recip(fabsf(run));
    float x = x0;
    for (int y = int(y0); y < height && y < y1; ++y) {
        const float top = y > y0 ? float(y) : y0;
        const float bottom = y + 1 < y1 ? float(y + 1) : y1;
        const float dy = bottom - top;
        const float next = x + dxdy * dy;
        if (outside) {
            cells[y * stride + (x0 <= 0 ? 0 : width)] += int32_t(dy * dir * coverageUnit);
        } else {
            // 1 / (px crossed in this row), used only when the piece spans several pixels
            span(y, x, next, dy * dir * coverageUnit, dy == 1 ? rowsPerPx : rowsPerPx * recip(dy));
        }
        x = next;
    }
}

// Adds the signed area of one line piece within a pixel row: xa..xb inside 0..width, d its signed height
// in coverage units, slope 1 / |xb - xa|. The last cell takes the rounding remainder, so the row's pieces
// add up to exactly int32_t(d) and every row sums back to zero past the shape.
RASTER_HOT __attribute__((always_inline)) inline void VectorRasterizer::span(int y, float xa, float xb, float d, float slope) {
    int32_t* row = cells + y * stride;
    const int32_t total = int32_t(d);
    if (xa < 0) xa = 0;
    if (xb < 0) xb = 0;
    if (xa > width) xa = float(width);
    if (xb > width) xb = float(width);
    const float lo = xa < xb ? xa : xb;
    const float hi = xa < xb ? xb : xa;
    const int loCell = int(lo);
    int hiCell = int(hi);  // ceil, hi >= 0
    if (float(hiCell) < hi) ++hiCell;

    if (hiCell <= loCell + 1) {
        // Within one pixel: the part right of the piece's mid x goes to the next pixel.
        const float mid = 0.5f * (xa + xb) - loCell;
        const int32_t right = int32_t(d * mid);
        row[loCell] += total - right;
        row[loCell + 1] += right;
        return;
    }

    // Across several pixels: the area under the piece, pixel by pixel. The pieces sum to d exactly.
    const float loFrac = lo - loCell;
    const float first = 0.5f * slope * (1 - loFrac) * (1 - loFrac);
    const float hiFrac = hi - hiCell + 1;
    const float last = 0.5f * slope * hiFrac * hiFrac;
    int32_t used = int32_t(d * first);
    row[loCell] += used;
    if (hiCell == loCell + 2) {
        const int32_t middle = int32_t(d * (1 - first - last));
        row[loCell + 1] += middle;
        used += middle;
    } else {
        const float second = slope * (1.5f - loFrac);
        const int32_t near = int32_t(d * (second - first));
        row[loCell + 1] += near;
        const int32_t step = int32_t(d * slope);
        for (int x = loCell + 2; x < hiCell - 1; ++x) row[x] += step;
        const float beforeLast = second + (hiCell - loCell - 3) * slope;
        const int32_t far = int32_t(d * (1 - beforeLast - last));
        row[hiCell - 1] += far;
        used += near + step * (hiCell - loCell - 3) + far;
    }
    row[hiCell] += total - used;
}

RasterBox VectorRasterizer::mergeMirrored(const uint8_t* left, const RasterBox& leftBox, const uint8_t* right,
                                          const RasterBox& rightBox, int seamX, uint8_t* out, int capacity) {
    // On screen the right half's canvas column x lands at 2 * seamX - 1 - x.
    const bool hasLeft = left && leftBox.width > 0 && leftBox.height > 0;
    const bool hasRight = right && rightBox.width > 0 && rightBox.height > 0;
    const int rx0 = 2 * seamX - (rightBox.x + rightBox.width), rx1 = 2 * seamX - rightBox.x;
    int x0 = hasLeft ? leftBox.x : rx0, x1 = hasLeft ? leftBox.x + leftBox.width : rx1;
    int y0 = hasLeft ? leftBox.y : rightBox.y, y1 = hasLeft ? leftBox.y + leftBox.height : rightBox.y + rightBox.height;
    if (hasRight) {
        if (rx0 < x0) x0 = rx0;
        if (rx1 > x1) x1 = rx1;
        if (rightBox.y < y0) y0 = rightBox.y;
        if (rightBox.y + rightBox.height > y1) y1 = rightBox.y + rightBox.height;
    }
    const int w = x1 - x0, h = y1 - y0;
    if ((!hasLeft && !hasRight) || w * h > capacity) return RasterBox();
    memset(out, 0, w * h);
    if (hasLeft) {
        for (int y = 0; y < leftBox.height; ++y)
            memcpy(out + (leftBox.y - y0 + y) * w + (leftBox.x - x0), left + y * leftBox.width, leftBox.width);
    }
    if (hasRight) {
        // Added, not overwritten: where the halves meet their anti-aliased edges sum to full coverage.
        for (int y = 0; y < rightBox.height; ++y) {
            uint8_t* dst = out + (rightBox.y - y0 + y) * w + (rx1 - 1 - x0);
            const uint8_t* src = right + y * rightBox.width;
            for (int x = 0; x < rightBox.width; ++x) {
                const int sum = dst[-x] + src[x];
                dst[-x] = sum > 255 ? 255 : uint8_t(sum);
            }
        }
    }
    return {x0, y0, w, h};
}

void VectorRasterizer::transformPoint(const FacePose& pose, float& x, float& y) {
    const float rx = (x - pose.pivotX) * pose.scaleX;
    const float ry = (y - pose.pivotY) * pose.scaleY + pose.skewY * (x - pose.pivotX);
    const float sine = pose.rotate == 0 ? 0 : sinf(pose.rotate), cosine = pose.rotate == 0 ? 1 : cosf(pose.rotate);
    x = pose.pivotX + pose.dx + pose.mirroredDx + cosine * rx - sine * ry;
    y = pose.pivotY + pose.dy + sine * rx + cosine * ry;
}
