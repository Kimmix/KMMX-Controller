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
#include "Vectors/nose/noseVectors.h"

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
// The clip's points at a pose, in pixels: linear between the keys around it, the end segment extended up to
// maxOvershoot past either end.
static std::vector<double> referencePoints(const VectorClip& clip, double pose) {
    const VectorKey* a = &clip.keys[0];
    const VectorKey* b = a;
    for (int k = 0; k < clip.keyCount; ++k) {
        if (clip.keys[k].frame <= pose) a = b = &clip.keys[k];
        if (clip.keys[k].frame >= pose) { b = &clip.keys[k]; break; }
    }
    if (clip.keyCount > 1 && pose < clip.keys[0].frame) { a = &clip.keys[0]; b = &clip.keys[1]; }
    if (clip.keyCount > 1 && pose > clip.last()) { a = &clip.keys[clip.keyCount - 2]; b = &clip.keys[clip.keyCount - 1]; }
    double t = b->frame == a->frame ? 0 : (pose - a->frame) / (b->frame - a->frame);
    t = std::min<double>(std::max<double>(t, -VectorRasterizer::maxOvershoot), 1 + VectorRasterizer::maxOvershoot);
    std::vector<double> points(clip.topology->anchorCount * 6);
    for (size_t i = 0; i < points.size(); ++i) points[i] = (a->points[i] + (b->points[i] - a->points[i]) * t) / 64.0;
    return points;
}

static std::vector<uint8_t> reference(const VectorClip& clip, const std::vector<double>& points, int w, int h);
static std::vector<uint8_t> reference(const VectorClip& clip, double pose, int w, int h) {
    return reference(clip, referencePoints(clip, pose), w, h);
}

static std::vector<uint8_t> reference(const VectorClip& clip, const std::vector<double>& points, int w, int h) {
    auto value = [&](int i) { return points[i]; };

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
    {"eyeBlink", &eyeBlinkClip, 32, 18}, {"eyeSleep", &eyeSleepClip, 32, 18},
    {"eyeUp", &eyeUpClip, 32, 18}, {"eyeLookSharp", &eyeLookSharpClip, 32, 18},
    {"eyeArrow", &eyeArrowClip, 32, 18}, {"eyeCircle", &eyeCircleClip, 32, 18},
    {"eyeSmile", &eyeSmileClip, 32, 18}, {"eyeAngry", &eyeAngryClip, 32, 18},
    {"eyeSharp", &eyeSharpClip, 32, 18}, {"eyeSad", &eyeSadClip, 32, 18},
    {"eyeCry", &eyeCryClip, 32, 18}, {"eyeDoubted", &eyeDoubtedClip, 32, 18},
    {"eyeRounded", &eyeRoundedClip, 32, 18}, {"eyeGiggle", &eyeGiggleClip, 32, 18},
    {"eyeUnimpressed", &eyeUnimpressedClip, 32, 18},
    {"mouthDefault", &mouthDefaultClip, 50, 14}, {"mouthAH", &mouthAHClip, 50, 14},
    {"mouthEE", &mouthEEClip, 50, 14}, {"mouthOH", &mouthOHClip, 50, 14},
    {"mouthOO", &mouthOOClip, 50, 14}, {"mouthTH", &mouthTHClip, 50, 14},
    {"mouthWah", &mouthWahClip, 50, 14}, {"mouthEh", &mouthEhClip, 50, 14},
    {"mouthPout", &mouthPoutClip, 50, 14}, {"mouthAngry", &mouthAngryClip, 50, 14},
    {"mouthShock", &mouthShockClip, 50, 14}, {"mouthWorry", &mouthWorryClip, 50, 14},
    {"mouthDrooling", &mouthDroolingClip, 50, 14}, {"mouthLower", &mouthLowerClip, 50, 14},
    {"mouthSmall", &mouthSmallClip, 50, 14}, {"noseNeutral", &noseNeutralClip, 8, 5},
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

// Every clip at its keys, between them and a little past both ends (extrapolated), against the reference fill.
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
            const auto want = reference(*c.clip, pose, c.w, c.h);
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
        const VectorClip& n = c.w == 32 ? eyeNeutralClip : c.w == 50 ? mouthNeutralClip : noseNeutralClip;
        assert(raster.render(n, 0, neutral.data(), c.w, c.h));
        assert(raster.render(*c.clip, 0, got.data(), c.w, c.h));
        assert(std::equal(got.begin(), got.begin() + c.w * c.h, neutral.begin()));
    }
}

static void expectNear(const std::vector<uint8_t>& got, const std::vector<uint8_t>& want, const char* what) {
    for (size_t i = 0; i < got.size(); ++i) {
        if (std::abs(got[i] - want[i]) > 4) {
            std::printf("%s: pixel %d is %d, reference %d\n", what, int(i), got[i], want[i]);
            assert(false);
        }
    }
}

// Past an end the pose extrapolates the end segment, but only up to maxOvershoot of it.
static void overshoot() {
    const float last = eyeSmileClip.last();
    std::vector<uint8_t> far(32 * 18), limit(32 * 18), at(32 * 18);
    raster.render(eyeSmileClip, last * 3, far.data(), 32, 18);
    raster.render(eyeSmileClip, last * (1 + VectorRasterizer::maxOvershoot), limit.data(), 32, 18);
    raster.render(eyeSmileClip, last, at.data(), 32, 18);
    assert(far == limit && limit != at);
    raster.render(eyeSmileClip, -last, far.data(), 32, 18);
    raster.render(eyeSmileClip, -last * VectorRasterizer::maxOvershoot, limit.data(), 32, 18);
    assert(far == limit);
    // A one-key clip has nothing to extrapolate.
    raster.render(eyeNeutralClip, 5, far.data(), 32, 18);
    raster.render(eyeNeutralClip, 0, at.data(), 32, 18);
    assert(far == at);
}

// A fading previous shape and a move and scale about a pivot, against the same done to the reference points.
static void blendAndMove() {
    std::vector<float> from(eyeTopology.anchorCount * 6);
    assert(VectorRasterizer::sample(eyeAngryClip, eyeAngryClip.last(), from.data()));
    const auto fromRef = referencePoints(eyeAngryClip, eyeAngryClip.last());
    for (size_t i = 0; i < from.size(); ++i) assert(std::fabs(from[i] - fromRef[i]) < 1e-4);

    for (float weight : {0.0f, 0.3f, 1.0f}) {
        FacePose pose(eyeSmileClip, 80.5f);
        pose.from = from.data();
        pose.fromWeight = weight;
        pose.dx = 1.3f;
        pose.mirroredDx = -0.4f;
        pose.dy = -0.6f;
        pose.scaleX = 0.9f;
        pose.scaleY = 1.12f;
        pose.pivotX = 14;
        pose.pivotY = 18;
        pose.skewY = -0.06f;
        std::vector<uint8_t> got(32 * 18);
        assert(raster.render(pose, got.data(), 32, 18));

        auto points = referencePoints(eyeSmileClip, 80.5);
        for (size_t i = 0; i < points.size(); i += 2) {
            const double x = points[i] + (fromRef[i] - points[i]) * weight;
            const double y = points[i + 1] + (fromRef[i + 1] - points[i + 1]) * weight;
            points[i] = 14 + (x - 14) * 0.9 + 1.3 - 0.4;
            points[i + 1] = 18 + (y - 18) * 1.12 - 0.6 - 0.06 * (x - 14);
        }
        expectNear(got, reference(eyeSmileClip, points, 32, 18), "blended, moved pose");
    }

    // Mixing into a buffer: keep = 1 leaves it, keep = 0 overwrites it.
    std::vector<float> mixed = from;
    VectorRasterizer::sample(eyeSmileClip, 127, mixed.data(), 1);
    assert(mixed == from);
    VectorRasterizer::sample(eyeSmileClip, 127, mixed.data(), 0);
    const auto smile = referencePoints(eyeSmileClip, 127);
    for (size_t i = 0; i < mixed.size(); ++i) assert(std::fabs(mixed[i] - smile[i]) < 1e-4);
    std::printf("  blend, move, scale and skew match the reference\n");
}

// The vector nose replaced a hand-drawn 8x5 bitmap; its outline was fitted to it, and should stay close.
static void noseLikeTheBitmap() {
    static const uint8_t old[40] = {
        0x42, 0xff, 0xff, 0xff, 0xb6, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x22, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2b, 0xff, 0xff,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2b, 0xff,
    };
    uint8_t got[40];
    assert(raster.render(noseNeutralClip, 0, got, 8, 5));
    int worst = 0;
    for (int i = 0; i < 40; ++i) worst = std::max(worst, std::abs(got[i] - old[i]));
    std::printf("  nose: largest difference from the old bitmap %d/255\n", worst);
    assert(worst <= 80);
}

// A fitted render matches a whole-canvas render of the same pose inside its box, and the whole-canvas one is empty
// outside it: the box fits the shape, anywhere on the canvas, clipped at its edges.
static void expectFitted(const FacePose& pose, const char* name) {
    constexpr int w = VectorRasterizer::maxWidth, h = VectorRasterizer::maxHeight;
    std::vector<uint8_t> whole(w * h), fitted(w * h, 7);
    assert(raster.render(pose, whole.data(), w, h));
    RasterBox box;
    assert(raster.renderFitted(pose, fitted.data(), w, h, box));
    assert(box.x >= 0 && box.y >= 0 && box.x + box.width <= w && box.y + box.height <= h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const bool inside = x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height;
            const int got = inside ? fitted[(y - box.y) * box.width + (x - box.x)] : 0;
            if (std::abs(got - whole[y * w + x]) > 1) {
                std::printf("%s: pixel %d,%d is %d fitted, %d whole (box %d,%d %dx%d)\n", name, x, y, got, whole[y * w + x],
                            box.x, box.y, box.width, box.height);
                assert(false);
            }
        }
}

static void fitted() {
    for (const VectorClip* clip : {&eyeNeutralClip, &eyeSmileClip, &mouthDefaultClip, &noseNeutralClip}) {
        FacePose pose(*clip, 0);
        expectFitted(pose, "at the origin");
        pose.dx = 15.3f, pose.dy = 4.6f;
        expectFitted(pose, "placed on the panel");
        pose.scaleX = 1.2f, pose.scaleY = 0.8f, pose.pivotX = 14, pose.pivotY = 18, pose.skewY = 0.05f;
        expectFitted(pose, "placed, scaled and skewed");
        pose.dx = -6.5f, pose.dy = -3.2f;
        expectFitted(pose, "hanging off the top left");
        pose.dx = 50.7f, pose.dy = 25.1f;
        expectFitted(pose, "hanging off the bottom right");
        pose.dx = 15.3f, pose.dy = 4.6f, pose.rotate = 0.12f;
        expectFitted(pose, "placed, scaled, skewed and turned");
    }

    // The box fits the shape: a 2x2 square at (10.5, 3.25) touches pixels 10-12 by 3-5, and the work follows it.
    Shape s;
    s.polygon({{10.5f, 3.25f}, {12.5f, 3.25f}, {12.5f, 5.25f}, {10.5f, 5.25f}});
    uint8_t out[9];
    RasterBox box;
    assert(raster.renderFitted(FacePose(s.done(), 0), out, 64, 32, box));
    assert(box.x == 10 && box.y == 3 && box.width == 3 && box.height == 3);
    assert(std::abs(out[0] - 96) <= 1 && out[4] == 255);  // 0.5 x 0.75 of the corner pixel, the middle one full

    // Wholly off the canvas: an empty box, nothing written.
    FacePose away(eyeNeutralClip, 0);
    away.dx = 200;
    out[0] = 7;
    assert(raster.renderFitted(away, out, 64, 32, box) && box.width == 0 && box.height == 0 && out[0] == 7);

    // The canvas may be wider than the rasterizer's: the box is what has to fit.
    FacePose far(s.done(), 0);
    far.dx = 100;
    assert(raster.renderFitted(far, out, 128, 32, box) && box.x == 110 && box.width == 3 && out[4] == 255);
    std::printf("  fitted boxes match whole-canvas renders, on and off the edges\n");
}

// Rotation: + turns clockwise on screen (y down) about the pivot.
static void rotation() {
    Shape s;
    s.polygon({{10, 10}, {12, 10}, {12, 12}, {10, 12}});
    FacePose pose(s.done(), 0);
    pose.pivotX = 10, pose.pivotY = 10, pose.rotate = 3.14159265f / 2;  // the square swings from right of the pivot to below it
    uint8_t out[16];
    RasterBox box;
    assert(raster.renderFitted(pose, out, 64, 32, box));
    assert(box.x == 8 && box.y == 10 && box.width == 2 && box.height == 2);
    for (int i = 0; i < 4; ++i) assert(out[i] >= 254);
    std::printf("  rotation: clockwise about the pivot\n");
}

// The mouth as the display draws it once it moves or turns: each half in its own canvas, joined at the seam (x 64).
// pivot on the seam, as the display needs for a turn.
static std::vector<uint8_t> joined(const VectorClip& clip, float dx, float rotate) {
    constexpr int offsetX = 14, offsetY = 9, seam = 64;
    std::vector<uint8_t> left(64 * 32), right(64 * 32), both(128 * 32), screen(128 * 32, 0);
    FacePose pose(clip, clip.last() / 2.0f);
    pose.pivotX = 50, pose.pivotY = 7;
    FacePose placed = pose, mirrored = pose;
    placed.dx = offsetX + dx, placed.dy = offsetY, placed.rotate = rotate;
    mirrored.dx = offsetX - dx, mirrored.dy = offsetY, mirrored.rotate = -rotate;
    RasterBox lb, rb;
    assert(raster.renderFitted(placed, left.data(), 128, 32, lb));
    assert(raster.renderFitted(mirrored, right.data(), 128, 32, rb));
    const RasterBox box = VectorRasterizer::mergeMirrored(left.data(), lb, right.data(), rb, seam, both.data(), int(both.size()));
    assert(box.width > 0 && box.x >= 0 && box.x + box.width <= 128 && box.y >= 0 && box.y + box.height <= 32);
    for (int y = 0; y < box.height; ++y)
        for (int x = 0; x < box.width; ++x) screen[(box.y + y) * 128 + box.x + x] = both[y * box.width + x];
    return screen;
}

static long coverage(const std::vector<uint8_t>& screen) {
    long sum = 0;
    for (uint8_t v : screen) sum += v;
    return sum;
}

static void seam() {
    for (const VectorClip* clip : {&mouthDefaultClip, &mouthWahClip, &mouthWorryClip, &mouthShockClip}) {
        // Still: the same as one raster mirrored, as drawn today.
        const std::vector<uint8_t> still = joined(*clip, 0, 0);
        std::vector<uint8_t> half(64 * 32);
        FacePose pose(*clip, clip->last() / 2.0f);
        pose.dx = 14, pose.dy = 9;
        RasterBox box;
        assert(raster.renderFitted(pose, half.data(), 64, 32, box));
        for (int y = 0; y < box.height; ++y)
            for (int x = 0; x < box.width; ++x) {
                const uint8_t v = half[y * box.width + x];
                assert(still[(box.y + y) * 128 + box.x + x] == v && still[(box.y + y) * 128 + 127 - box.x - x] == v);
            }

        // Moved by whole pixels: the same face, moved.
        const std::vector<uint8_t> moved = joined(*clip, 2, 0);
        for (int y = 0; y < 32; ++y)
            for (int x = 0; x < 126; ++x) assert(moved[y * 128 + x + 2] == still[y * 128 + x]);

        // Moved by half a pixel or turned: no dim line where the halves meet, the face keeps its brightness (within
        // rounding: about 10; a seam drawn over instead of added loses 200-800).
        const long full = coverage(still);
        assert(std::labs(coverage(joined(*clip, 0.5f, 0)) - full) < 100);
        const std::vector<uint8_t> turned = joined(*clip, 0, 0.08f), back = joined(*clip, 0, -0.08f);
        assert(std::labs(coverage(turned) - full) < 100);

        // Turned one way is the mirror image of turned the other way: both halves turn together.
        for (int y = 0; y < 32; ++y)
            for (int x = 0; x < 128; ++x) assert(std::abs(turned[y * 128 + x] - back[y * 128 + 127 - x]) <= 1);
    }
    std::printf("  seam: halves join, move and turn as one\n");
}

int main() {
    seam();
    rotation();
    fitted();
    geometry();
    noseLikeTheBitmap();
    neutralStart();
    curves();
    overshoot();
    blendAndMove();
    generatedClips();
}
