#include "VectorRasterizer.h"
#include <math.h>
#include <string.h>

bool VectorRasterizer::render(const VectorClip& clip, float pose, uint8_t* out, int w, int h) {
    if (clip.topology == nullptr || clip.keys == nullptr || clip.keyCount == 0) return false;
    if (w <= 0 || h <= 0 || w > maxWidth || h > maxHeight) return false;
    width = w;
    height = h;
    memset(cells, 0, sizeof(float) * stride * height);

    // The two keys around the pose and how far between them it is.
    const VectorKey* a = &clip.keys[0];
    const VectorKey* b = a;
    float t = 0;
    for (uint8_t k = 0; k + 1 < clip.keyCount; ++k) {
        a = &clip.keys[k];
        b = &clip.keys[k + 1];
        if (pose <= b->frame) break;
    }
    if (pose <= a->frame) b = a;
    else if (pose >= b->frame) a = b;
    else t = (pose - a->frame) / float(b->frame - a->frame);

    const float scale = 1.0f / vectorUnitsPerPixel;
    const int16_t* pa = a->points;
    const int16_t* pb = b->points;
    const bool blend = a != b && t > 0;
    auto value = [&](int i) {
        const float va = pa[i];
        return (blend ? va + (pb[i] - va) * t : va) * scale;
    };

    const VectorTopology& topology = *clip.topology;
    int base = 0;
    for (uint8_t c = 0; c < topology.contourCount; ++c) {
        const int n = topology.contourSizes[c];
        for (int i = 0; i < n; ++i) {
            const int from = (base + i) * 6;
            const int to = (base + (i + 1) % n) * 6;
            const float x0 = value(from), y0 = value(from + 1);
            const float x1 = value(from + 4), y1 = value(from + 5);  // outgoing handle
            const float x2 = value(to + 2), y2 = value(to + 3);      // incoming handle
            const float x3 = value(to), y3 = value(to + 1);
            if (x1 == x0 && y1 == y0 && x2 == x3 && y2 == y3) line(x0, y0, x3, y3);
            else cubic(x0, y0, x1, y1, x2, y2, x3, y3);
        }
        base += n;
    }

    for (int y = 0; y < height; ++y) {
        const float* row = cells + y * stride;
        uint8_t* dst = out + y * width;
        float sum = 0;
        for (int x = 0; x < width; ++x) {
            sum += row[x];
            float coverage = fabsf(sum);
            if (coverage > 1) coverage = 1;
            dst[x] = uint8_t(coverage * 255 + 0.5f);
        }
    }
    return true;
}

void VectorRasterizer::cubic(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
    // Wang's formula: segments needed to keep a flattened cubic within `flatness` of the curve.
    const float ddx = fmaxf(fabsf(x0 - 2 * x1 + x2), fabsf(x1 - 2 * x2 + x3));
    const float ddy = fmaxf(fabsf(y0 - 2 * y1 + y2), fabsf(y1 - 2 * y2 + y3));
    int segments = int(ceilf(sqrtf(0.75f * sqrtf(ddx * ddx + ddy * ddy) / flatness)));
    if (segments < 1) segments = 1;
    if (segments > 32) segments = 32;

    float px = x0, py = y0;
    for (int i = 1; i <= segments; ++i) {
        const float t = float(i) / segments, u = 1 - t;
        const float b0 = u * u * u, b1 = 3 * u * u * t, b2 = 3 * u * t * t, b3 = t * t * t;
        const float x = b0 * x0 + b1 * x1 + b2 * x2 + b3 * x3;
        const float y = b0 * y0 + b1 * y1 + b2 * y2 + b3 * y3;
        line(px, py, x, y);
        px = x;
        py = y;
    }
}

void VectorRasterizer::line(float x0, float y0, float x1, float y1) {
    if (y0 == y1) return;
    // Split where the line crosses the left or right edge, so each part lies on one side and clamping
    // x to the canvas below is exact (a part off the left edge becomes a vertical line at x = 0).
    const float edges[2] = {0, float(width)};
    for (const float edge : edges) {
        if ((x0 < edge && x1 > edge) || (x0 > edge && x1 < edge)) {
            const float ym = y0 + (y1 - y0) * (edge - x0) / (x1 - x0);
            line(x0, y0, edge, ym);
            line(edge, ym, x1, y1);
            return;
        }
    }

    float dir = 1;
    if (y0 > y1) {
        float s = x0; x0 = x1; x1 = s;
        s = y0; y0 = y1; y1 = s;
        dir = -1;
    }
    if (y1 <= 0 || y0 >= height) return;
    const float dxdy = (x1 - x0) / (y1 - y0);
    if (y0 < 0) {
        x0 -= y0 * dxdy;
        y0 = 0;
    }
    if (y1 > height) y1 = float(height);

    const float right = float(width);
    float x = x0;
    for (int y = int(y0); y < height && y < y1; ++y) {
        const float top = y > y0 ? float(y) : y0;
        const float bottom = y + 1 < y1 ? float(y + 1) : y1;
        const float dy = bottom - top;
        const float next = x + dxdy * dy;
        const float xa = x < 0 ? 0 : (x > right ? right : x);
        const float xb = next < 0 ? 0 : (next > right ? right : next);
        span(y, xa, xb, dy * dir);
        x = next;
    }
}

// Adds the signed area of one line piece within a pixel row: xa..xb inside 0..width, d its signed height.
void VectorRasterizer::span(int y, float xa, float xb, float d) {
    float* row = cells + y * stride;
    const float lo = xa < xb ? xa : xb;
    const float hi = xa < xb ? xb : xa;
    const int loCell = int(lo);
    const int hiCell = int(ceilf(hi));

    if (hiCell <= loCell + 1) {
        // Within one pixel: the part right of the piece's mid x goes to the next pixel.
        const float mid = 0.5f * (xa + xb) - loCell;
        row[loCell] += d - d * mid;
        row[loCell + 1] += d * mid;
        return;
    }

    // Across several pixels: the area under the piece, pixel by pixel.
    const float slope = 1 / (hi - lo);
    const float loFrac = lo - loCell;
    const float first = 0.5f * slope * (1 - loFrac) * (1 - loFrac);
    const float hiFrac = hi - hiCell + 1;
    const float last = 0.5f * slope * hiFrac * hiFrac;
    row[loCell] += d * first;
    if (hiCell == loCell + 2) {
        row[loCell + 1] += d * (1 - first - last);
    } else {
        const float second = slope * (1.5f - loFrac);
        row[loCell + 1] += d * (second - first);
        for (int x = loCell + 2; x < hiCell - 1; ++x) row[x] += d * slope;
        const float beforeLast = second + (hiCell - loCell - 3) * slope;
        row[hiCell - 1] += d * (1 - beforeLast - last);
    }
    row[hiCell] += d * last;
}
