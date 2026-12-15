// SPDX-License-Identifier: MIT
#include "hue_strip/dimgrid_engine.h"

#include "hue_strip/profile.h"

#include <cmath>

namespace hue_strip {

namespace {
constexpr float kFS = 65535.f;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool inside(const float g[3][2], float x, float y) {
    auto s = [](float px, float py, const float* a, const float* b) {
        return (px - b[0]) * (a[1] - b[1]) - (a[0] - b[0]) * (py - b[1]);
    };
    float d1 = s(x, y, g[0], g[1]), d2 = s(x, y, g[1], g[2]), d3 = s(x, y, g[2], g[0]);
    bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
    return !(neg && pos);
}

void clampGamut(const float g[3][2], float& x, float& y) {
    if (inside(g, x, y)) return;
    float best = 1e9f, bx = x, by = y;
    for (int e = 0; e < 3; ++e) {
        const float* a = g[e];
        const float* b = g[(e + 1) % 3];
        float dx = b[0] - a[0], dy = b[1] - a[1];
        float t = clampf(((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy), 0.f, 1.f);
        float px = a[0] + t * dx, py = a[1] + t * dy;
        float d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d < best) { best = d; bx = px; by = py; }
    }
    x = bx; y = by;
}

uint16_t toU16(float v) {
    if (v <= 0.f) return 0;
    if (v >= kFS) return 65535;
    return static_cast<uint16_t>(v + 0.5f);
}

// Node (i, j) of a row-compact grid; outside the stored range the nearest stored node.
void node(const HueGrid& g, int i, int j, float out[5]) {
    while (j > 0 && g.row_count[j] == 0) --j;
    while (j < g.ny - 1 && g.row_count[j] == 0) ++j;
    int di = i - static_cast<int>(g.row_start[j]);
    if (di < 0) di = 0;
    if (di > static_cast<int>(g.row_count[j]) - 1) di = static_cast<int>(g.row_count[j]) - 1;
    const uint32_t k = (g.row_offset[j] + static_cast<uint32_t>(di)) * 5;
    for (int c = 0; c < 5; ++c) out[c] = (g.u16 ? static_cast<float>(g.u16[k + c]) : static_cast<float>(g.i16[k + c])) * g.scale;
}

void bilinear(const HueGrid& g, float x0, float y0, float x, float y, float out[5]) {
    const float fx = (x - x0) / g.step, fy = (y - y0) / g.step;
    int i = static_cast<int>(std::floor(fx)), j = static_cast<int>(std::floor(fy));
    if (i < 0) i = 0;
    if (j < 0) j = 0;
    if (i > g.nx - 2) i = g.nx - 2;
    if (j > g.ny - 2) j = g.ny - 2;
    const float tx = fx - i, ty = fy - j;
    float a[5], b[5], c[5], d[5];
    node(g, i, j, a); node(g, i + 1, j, b); node(g, i, j + 1, c); node(g, i + 1, j + 1, d);
    for (int k = 0; k < 5; ++k)
        out[k] = a[k] * (1 - tx) * (1 - ty) + b[k] * tx * (1 - ty) + c[k] * (1 - tx) * ty + d[k] * tx * ty;
}
}  // namespace

float HueDimGridEngine::lum(const float v[5]) const {
    float s = 0.f;
    for (int c = 0; c < 5; ++c) s += v[c] * d_.lum[c];
    return s;
}

void HueDimGridEngine::dev(float x, float y, float b, float out[5]) const {
    // Levels: d_.levels plus ref_level (deviation 0), all ascending when merged.
    const int n = d_.n_levels;
    auto level = [&](int k) -> float { return d_.levels[k]; };
    auto grid = [&](float lv, int k, float o[5]) {
        if (k < 0 || lv == d_.ref_level) { for (int c = 0; c < 5; ++c) o[c] = 0.f; return; }
        bilinear(d_.dev[k], d_.x0, d_.y0, x, y, o);
    };
    // merged list position of b
    float lo_l = -1.f, hi_l = -1.f;
    int lo_k = -1, hi_k = -1;  // -1 = ref level
    float first = d_.ref_level, last = d_.ref_level;
    int first_k = -1, last_k = -1;
    if (n > 0 && level(0) < first) { first = level(0); first_k = 0; }
    if (n > 0 && level(n - 1) > last) { last = level(n - 1); last_k = n - 1; }
    if (b <= first) { grid(first, first_k, out); return; }
    if (b >= last) { grid(last, last_k, out); return; }
    // find bracketing entries among levels + ref
    lo_l = first; lo_k = first_k; hi_l = last; hi_k = last_k;
    for (int k = 0; k < n; ++k) {
        const float lv = level(k);
        if (lv <= b && lv >= lo_l) { lo_l = lv; lo_k = k; }
        if (lv >= b && lv <= hi_l) { hi_l = lv; hi_k = k; }
    }
    const float r = d_.ref_level;
    if (r <= b && r >= lo_l) { lo_l = r; lo_k = -1; }
    if (r >= b && r <= hi_l) { hi_l = r; hi_k = -1; }
    float a[5], c[5];
    grid(lo_l, lo_k, a);
    if (hi_l == lo_l) { for (int i = 0; i < 5; ++i) out[i] = a[i]; return; }
    grid(hi_l, hi_k, c);
    const float t = (b - lo_l) / (hi_l - lo_l);
    for (int i = 0; i < 5; ++i) out[i] = a[i] + (c[i] - a[i]) * t;
}

void HueDimGridEngine::unclamped(float x, float y, float b, float out[5]) const {
    const int bi = static_cast<int>(b);
    const float t = b - static_cast<float>(bi);
    const float fb = d_.F[bi] + (d_.F[bi < 254 ? bi + 1 : 254] - d_.F[bi]) * t;
    float r[5], e[5];
    bilinear(d_.ref, d_.x0, d_.y0, x, y, r);
    dev(x, y, b, e);
    for (int c = 0; c < 5; ++c) {
        const float v = (r[c] + e[c]) * fb;
        out[c] = v > 0.f ? v : 0.f;
    }
}

void HueDimGridEngine::mapXY(float x, float y, float b, float out[5]) const {
    clampGamut(d_.gamut, x, y);
    b = clampf(b, 1.f, 254.f);
    if (b >= 254.f) { bilinear(d_.fine, d_.x0, d_.y0, x, y, out); return; }
    float v[5];
    unclamped(x, y, b, v);
    float mx = 0.f;
    for (int c = 0; c < 5; ++c) mx = v[c] > mx ? v[c] : mx;
    if (mx < kFS - 0.5f) { for (int c = 0; c < 5; ++c) out[c] = v[c]; return; }
    float V[5];
    bilinear(d_.fine, d_.x0, d_.y0, x, y, V);
    float lo = 1.f, hi = b, tmp[5];
    for (int it = 0; it < 30; ++it) {
        const float mid = (lo + hi) * 0.5f;
        unclamped(x, y, mid, tmp);
        float m = 0.f;
        for (int c = 0; c < 5; ++c) m = tmp[c] > m ? tmp[c] : m;
        if (m >= kFS) hi = mid; else lo = mid;
    }
    float vh[5];
    unclamped(x, y, lo, vh);
    const float yt = lum(v), yh = lum(vh), ym = lum(V);
    if (ym <= yh + 1e-6f) { for (int c = 0; c < 5; ++c) out[c] = V[c]; return; }
    const float t = clampf((yt - yh) / (ym - yh), 0.f, 1.f);
    for (int c = 0; c < 5; ++c) out[c] = vh[c] + (V[c] - vh[c]) * t;
}

float HueDimGridEngine::briForLum(float x, float y, float target) const {
    float v[5];
    mapXY(x, y, 254.f, v);
    if (lum(v) <= target) return 254.f;
    float lo = 1.f, hi = 254.f;
    for (int it = 0; it < 24; ++it) {
        const float mid = (lo + hi) * 0.5f;
        mapXY(x, y, mid, v);
        if (lum(v) < target) lo = mid; else hi = mid;
    }
    return lo;
}

bool HueDimGridEngine::renderGradient(const GradientSet& set, const GradientScene& scene, float brightness,
                                      RawPixel* out, size_t n) const {
    if (scene.points == nullptr) return ct_.renderGradient(set, scene, brightness, out, n);
    const float bri = clampf(brightness, 0.f, 1.f);
    const int m = set.units;
    float hb = bri * 254.f;
    if (hb > 0.f && hb < 1.f) hb = 1.f;
    const int bi = static_cast<int>(hb);
    const float ft = hb - static_cast<float>(bi);
    const float fb = d_.F[bi] + (d_.F[bi < 254 ? bi + 1 : 254] - d_.F[bi]) * ft;
    const float scale = d_.F[254] > 0.f ? fb / d_.F[254] : 0.f;
    for (size_t k = 0; k < n; ++k) {
        if (bri <= 0.f || m == 0) { out[k] = RawPixel{}; continue; }
        const float p = (n > 1 && m > 1) ? static_cast<float>(n - 1 - k) / static_cast<float>(n - 1) * (m - 1) : 0.f;
        int i = static_cast<int>(p);
        if (i > m - 2) i = m > 1 ? m - 2 : 0;
        const int j = m > 1 ? i + 1 : i;
        const float t = m > 1 ? p - i : 0.f;
        const float* a = scene.points + i * 3;
        const float* b = scene.points + j * 3;
        const float x = a[0] + (b[0] - a[0]) * t, y = a[1] + (b[1] - a[1]) * t, Y = a[2] + (b[2] - a[2]) * t;
        float u[5];
        for (int c = 0; c < 5; ++c)
            u[c] = scene.frame[i * 5 + c] + (static_cast<float>(scene.frame[j * 5 + c]) - scene.frame[i * 5 + c]) * t;
        const float yc = lum(u);
        const float target = Y * scale;
        if (target <= 0.f) { out[k] = RawPixel{}; continue; }
        if (target >= yc) { for (int c = 0; c < 5; ++c) out[k].set_channel(c, toU16(u[c])); continue; }
        float e254[5], v[5];
        mapXY(x, y, briForLum(x, y, yc), e254);
        mapXY(x, y, briForLum(x, y, target), v);
        const float w = yc > 0.f ? target / yc : 0.f;
        for (int c = 0; c < 5; ++c) out[k].set_channel(c, toU16(v[c] + (u[c] - e254[c]) * w));
    }
    return true;
}

bool HueDimGridEngine::map(const ColorRequest& req, RawPixel& out) const {
    if (req.mode == ColorMode::kRaw) { out = req.raw; return true; }
    const float bri = clampf(req.brightness, 0.f, 1.f);
    if (bri <= 0.f) { out = RawPixel{}; return true; }
    float hb = bri * 254.f;
    if (hb < 1.f) hb = 1.f;
    float v[5];
    switch (req.mode) {
    case ColorMode::kXY: mapXY(req.x, req.y, hb, v); break;
    case ColorMode::kMired: ct_.mapMired(req.mired, hb, v); break;
    case ColorMode::kRGB16: {
        if (req.r == 0 && req.g == 0 && req.b == 0) { out = RawPixel{}; return true; }
        float x, y;
        HueTableEngine::rgbToXY(req.r / 65535.f, req.g / 65535.f, req.b / 65535.f, x, y);
        mapXY(x, y, hb, v);
        break;
    }
    default: return false;
    }
    for (int c = 0; c < 5; ++c) out.set_channel(c, toU16(v[c]));
    return true;
}

}  // namespace hue_strip
