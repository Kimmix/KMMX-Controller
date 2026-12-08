// VectorRasterizer against exact geometry and against an independent reference fill of every generated clip.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

#define PROGMEM
#include "Renderer/VectorRasterizer.h"
#include "Vectors/eyes/eyeVectors.h"
#include "Vectors/mouth/mouthVectors.h"

static VectorRasterizer raster;

// ---------------------------------------------------------------- hand-made shapes

struct Shape {
    std::vector<uint8_t> sizes;
    std::vector<int16_t> points;
    VectorTopology topology;
    VectorKey key;
    VectorClip clip;

    // Adds a polygon contour (straight sides: handles on their anchors), coordinates in pixels.
    void polygon(std::initializer_list<std::pair<float, float>> corners) {
        sizes.push_back(uint8_t(corners.size()));
        for (const auto& c : corners) {
            const int16_t x = int16_t(std::lround(c.first * vectorUnitsPerPixel));
            const int16_t y = int16_t(std::lround(c.second * vectorUnitsPerPixel));
            for (int i = 0; i < 3; ++i) {
                points.push_back(x);
                points.push_back(y);
            }
        }
    }
    // Adds a circle as four cubic Béziers (anchors with handles), coordinates in pixels.
    void circle(float cx, float cy, float r) {
        const float k = 0.5523f * r;
        const float anchors[4][6] = {
            {cx + r, cy, cx + r, cy - k, cx + r, cy + k},
            {cx, cy + r, cx + k, cy + r, cx - k, cy + r},
            {cx - r, cy, cx - r, cy + k, cx - r, cy - k},
            {cx, cy - r, cx - k, cy - r, cx + k, cy - r},
        };
        sizes.push_back(4);
        for (const auto& a : anchors)
            for (float v : a) points.push_back(int16_t(std::lround(v * vectorUnitsPerPixel)));
    }
    const VectorClip& done() {
        uint16_t anchors = 0;
        for (uint8_t s : sizes) anchors += s;
        topology = {sizes.data(), uint8_t(sizes.size()), anchors};
        key = {0, points.data()};
        clip = {&topology, &key, 1, 1, 0};
        return clip;
    }
};

// Area of the unit pixel (px, py) covered by the axis-aligned rectangle, 0-255.
static int rectCoverage(int px, int py, float x0, float y0, float x1, float y1) {
    const float w = std::max(0.0f, std::min(x1, px + 1.0f) - std::max(x0, float(px)));
    const float h = std::max(0.0f, std::min(y1, py + 1.0f) - std::max(y0, float(py)));
    return int(w * h * 255 + 0.5f);
}

static void expectRect(const VectorClip& clip, int w, int h, float x0, float y0, float x1, float y1, const char* name) {
    std::vector<uint8_t> out(w * h);
    assert(raster.render(clip, 0, out.data(), w, h));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int expected = rectCoverage(x, y, std::max(0.0f, x0), std::max(0.0f, y0), std::min(float(w), x1), std::min(float(h), y1));
            if (std::abs(out[y * w + x] - expected) > 1) {
                std::printf("%s: pixel %d,%d is %d, expected %d\n", name, x, y, out[y * w + x], expected);
                assert(false);
            }
        }
}

static void geometry() {
    {  // sub-pixel rectangle, both windings
        Shape cw, ccw;
        cw.polygon({{1.25f, 1.5f}, {3.75f, 1.5f}, {3.75f, 3.5f}, {1.25f, 3.5f}});
        ccw.polygon({{1.25f, 1.5f}, {1.25f, 3.5f}, {3.75f, 3.5f}, {3.75f, 1.5f}});
        expectRect(cw.done(), 8, 6, 1.25f, 1.5f, 3.75f, 3.5f, "rectangle");
        expectRect(ccw.done(), 8, 6, 1.25f, 1.5f, 3.75f, 3.5f, "rectangle, other winding");
    }
    {  // reaching past every edge of the canvas
        Shape s;
        s.polygon({{-5, -3}, {20, -3}, {20, 12}, {-5, 12}});
        expectRect(s.done(), 10, 6, -5, -3, 20, 12, "past every edge");
    }
    {  // cut by the left and right edges
        Shape s;
        s.polygon({{-2.5f, 1}, {1.5f, 1}, {1.5f, 4}, {-2.5f, 4}});
        expectRect(s.done(), 6, 5, -2.5f, 1, 1.5f, 4, "left edge");
        Shape r;
        r.polygon({{4.25f, 0.5f}, {9, 0.5f}, {9, 2}, {4.25f, 2}});
        expectRect(r.done(), 6, 3, 4.25f, 0.5f, 9, 2, "right edge");
    }
    {  // a hole (opposite winding inside) stays empty; same-winding overlap merges
        Shape s;
        s.polygon({{0, 0}, {6, 0}, {6, 6}, {0, 6}});
        s.polygon({{2, 2}, {2, 4}, {4, 4}, {4, 2}});
        std::vector<uint8_t> out(36);
        assert(raster.render(s.done(), 0, out.data(), 6, 6));
        assert(out[2 * 6 + 2] == 0 && out[3 * 6 + 3] == 0 && out[0] == 255 && out[5 * 6 + 5] == 255);
        Shape m;
        m.polygon({{0, 0}, {4, 0}, {4, 2}, {0, 2}});
        m.polygon({{2, 0}, {6, 0}, {6, 2}, {2, 2}});
        expectRect(m.done(), 6, 2, 0, 0, 6, 2, "same-winding overlap");
    }
    {  // a 45-degree triangle: half of each diagonal pixel
        Shape s;
        s.polygon({{0, 0}, {4, 0}, {0, 4}});
        std::vector<uint8_t> out(16);
        assert(raster.render(s.done(), 0, out.data(), 4, 4));
        for (int i = 0; i < 4; ++i) assert(std::abs(out[i * 4 + (3 - i)] - 128) <= 1);
        assert(out[0] == 255 && out[15] == 0);
    }
    {  // coverage rounds to nearest: half a pixel is 128, not 127
        Shape s;
        s.polygon({{0.5f, 0}, {2, 0}, {2, 1}, {0.5f, 1}});
        uint8_t out[3];
        assert(raster.render(s.done(), 0, out, 3, 1));
        assert(out[0] == 128 && out[1] == 255 && out[2] == 0);
    }
    {  // an empty clip or an oversized canvas leaves the output alone
        uint8_t out[4] = {7, 7, 7, 7};
        VectorClip empty = {};
        assert(!raster.render(empty, 0, out, 2, 2) && out[0] == 7);
        Shape s;
        s.polygon({{0, 0}, {1, 0}, {1, 1}});
        assert(!raster.render(s.done(), 0, out, VectorRasterizer::maxWidth + 1, 1) && out[0] == 7);
    }
    std::printf("  geometry: exact\n");
}

// ---------------------------------------------------------------- reference fill

// Non-zero fill, exact across each sample row and sampled 64 times per pixel row; curves cut into 64 lines.
// Shares nothing with VectorRasterizer but the clip format.
static std::vector<uint8_t> reference(const VectorClip& clip, double pose, int w, int h) {
    const VectorKey* a = &clip.keys[0];
    const VectorKey* b = a;
    for (int k = 0; k < clip.keyCount; ++k) {
        if (clip.keys[k].frame <= pose) a = b = &clip.keys[k];
        if (clip.keys[k].frame >= pose) { b = &clip.keys[k]; break; }
    }
    const double t = b->frame == a->frame ? 0 : (pose - a->frame) / (b->frame - a->frame);
    auto value = [&](int i) { return (a->points[i] + (b->points[i] - a->points[i]) * t) / 64.0; };

    struct Edge { double x0, y0, x1, y1; };
    std::vector<Edge> edges;
    int base = 0;
    for (int c = 0; c < clip.topology->contourCount; ++c) {
        const int n = clip.topology->contourSizes[c];
        for (int i = 0; i < n; ++i) {
            const int p = (base + i) * 6, q = (base + (i + 1) % n) * 6;
            const double X[4] = {value(p), value(p + 4), value(q + 2), value(q)};
            const double Y[4] = {value(p + 1), value(p + 5), value(q + 3), value(q + 1)};
            double px = X[0], py = Y[0];
            for (int s = 1; s <= 64; ++s) {
                const double u = s / 64.0, v = 1 - u;
                const double x = v * v * v * X[0] + 3 * v * v * u * X[1] + 3 * v * u * u * X[2] + u * u * u * X[3];
                const double y = v * v * v * Y[0] + 3 * v * v * u * Y[1] + 3 * v * u * u * Y[2] + u * u * u * Y[3];
                edges.push_back({px, py, x, y});
                px = x;
                py = y;
            }
        }
        base += n;
    }

    const int samples = 64;
    std::vector<double> coverage(w * h, 0);
    std::vector<std::pair<double, int>> crossings;
    for (int y = 0; y < h; ++y)
        for (int s = 0; s < samples; ++s) {
            const double sy = y + (s + 0.5) / samples;
            crossings.clear();
            for (const Edge& e : edges) {
                if ((e.y0 <= sy) == (e.y1 <= sy)) continue;
                crossings.push_back({e.x0 + (sy - e.y0) * (e.x1 - e.x0) / (e.y1 - e.y0), e.y1 > e.y0 ? 1 : -1});
            }
            std::sort(crossings.begin(), crossings.end());
            int winding = 0;
            for (size_t i = 0; i + 1 < crossings.size(); ++i) {
                winding += crossings[i].second;
                if (winding == 0) continue;
                const double x0 = std::max(0.0, crossings[i].first), x1 = std::min(double(w), crossings[i + 1].first);
                for (int x = int(std::floor(x0)); x < x1 && x < w; ++x)
                    coverage[y * w + x] += (std::min(x1, x + 1.0) - std::max(x0, double(x))) / samples;
            }
        }
    std::vector<uint8_t> out(w * h);
    for (int i = 0; i < w * h; ++i) out[i] = uint8_t(std::min(1.0, coverage[i]) * 255 + 0.5);
    return out;
}

struct Named { const char* name; const VectorClip* clip; int w, h; };

static const Named clips[] = {
    {"eyeNeutral", &eyeNeutralClip, 32, 18}, {"mouthNeutral", &mouthNeutralClip, 50, 14},
    {"eyeBlink", &eyeBlinkVClip, 32, 18}, {"eyeSleep", &eyeSleepVClip, 32, 18},
    {"eyeUp", &eyeUpVClip, 32, 18}, {"eyeLookSharp", &eyeLookSharpVClip, 32, 18},
    {"eyeArrow", &eyeArrowVClip, 32, 18}, {"eyeCircle", &eyeCircleVClip, 32, 18},
    {"eyeSmile", &eyeSmileVClip, 32, 18}, {"eyeAngry", &eyeAngryVClip, 32, 18},
    {"eyeSharp", &eyeSharpVClip, 32, 18}, {"eyeSad", &eyeSadVClip, 32, 18},
    {"eyeCry", &eyeCryVClip, 32, 18}, {"eyeDoubted", &eyeDoubtedVClip, 32, 18},
    {"eyeRounded", &eyeRoundedVClip, 32, 18}, {"eyeGiggle", &eyeGiggleVClip, 32, 18},
    {"eyeUnimpressed", &eyeUnimpressedVClip, 32, 18},
    {"mouthDefault", &mouthDefaultVClip, 50, 14}, {"mouthAH", &mouthAHVClip, 50, 14},
    {"mouthEE", &mouthEEVClip, 50, 14}, {"mouthOH", &mouthOHVClip, 50, 14},
    {"mouthOO", &mouthOOVClip, 50, 14}, {"mouthTH", &mouthTHVClip, 50, 14},
    {"mouthWah", &mouthWahVClip, 50, 14}, {"mouthEh", &mouthEhVClip, 50, 14},
    {"mouthPout", &mouthPoutVClip, 50, 14}, {"mouthAngry", &mouthAngryVClip, 50, 14},
    {"mouthShock", &mouthShockVClip, 50, 14}, {"mouthWorry", &mouthWorryVClip, 50, 14},
    {"mouthDrooling", &mouthDroolingVClip, 50, 14}, {"mouthLower", &mouthLowerVClip, 50, 14},
    {"mouthSmall", &mouthSmallVClip, 50, 14},
};

// The face art is all straight lines today, so curves get their own check: circles, small and large.
static void curves() {
    for (float r : {1.6f, 4.3f, 7.9f}) {
        Shape s;
        s.circle(10.3f, 8.6f, r);
        const VectorClip& clip = s.done();
        std::vector<uint8_t> got(20 * 17);
        assert(raster.render(clip, 0, got.data(), 20, 17));
        const auto want = reference(clip, 0, 20, 17);
        for (int i = 0; i < 20 * 17; ++i) {
            if (std::abs(got[i] - want[i]) > 4) {
                std::printf("circle r=%.1f: pixel %d is %d, reference %d\n", r, i, got[i], want[i]);
                assert(false);
            }
        }
    }
    std::printf("  curves: circles match the reference\n");
}

// Every clip at its keys, between them and past both ends, against the reference fill.
static void generatedClips() {
    const int tolerance = 4;  // of 255: the reference samples rows 64 times, curves flatten to 0.02 px
    int worst = 0, flips = 0, poses = 0;
    for (const Named& c : clips) {
        const float last = c.clip->last();
        const float sample[] = {-3, 0, 0.37f * last, 0.5f, last / 2, last - 0.5f, last, last + 3};
        int clipWorst = 0;
        for (float pose : sample) {
            std::vector<uint8_t> got(c.w * c.h);
            assert(raster.render(*c.clip, pose, got.data(), c.w, c.h));
            const auto want = reference(*c.clip, std::min<double>(std::max<double>(pose, 0), last), c.w, c.h);
            for (int i = 0; i < c.w * c.h; ++i) {
                clipWorst = std::max(clipWorst, std::abs(got[i] - want[i]));
                if ((got[i] > 40) != (want[i] > 40)) ++flips;
            }
            ++poses;
        }
        if (clipWorst > tolerance) {
            std::printf("%s differs from the reference by %d/255\n", c.name, clipWorst);
            assert(false);
        }
        worst = std::max(worst, clipWorst);
    }
    std::printf("  %d clips, %d poses: largest difference from the reference %d/255, %d pixel(s) across the cutoff\n",
                int(sizeof(clips) / sizeof(clips[0])), poses, worst, flips);
}

// Key 0 is the Neutral pose, so pose 0 of every clip draws exactly the neutral shape.
static void neutralStart() {
    std::vector<uint8_t> neutral(50 * 14), got(50 * 14);
    for (const Named& c : clips) {
        const VectorClip& n = c.w == 32 ? eyeNeutralClip : mouthNeutralClip;
        raster.render(n, 0, neutral.data(), c.w, c.h);
        raster.render(*c.clip, 0, got.data(), c.w, c.h);
        assert(std::equal(got.begin(), got.begin() + c.w * c.h, neutral.begin()));
    }
}

int main() {
    geometry();
    neutralStart();
    curves();
    generatedClips();
}
