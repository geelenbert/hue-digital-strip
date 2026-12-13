// SPDX-License-Identifier: MIT
#include "hue_strip/table_engine.h"

#include <cmath>

namespace hue_strip {

namespace {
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
    if (v >= 65535.f) return 65535;
    return static_cast<uint16_t>(v + 0.5f);
}
}  // namespace

float HueTableEngine::fv(float b, int c) const {
    b = clampf(b, 0.f, 254.f);
    int i = static_cast<int>(b);
    if (i >= 254) return d_.bcurve[254 * 5 + c];
    float t = b - static_cast<float>(i);
    return d_.bcurve[i * 5 + c] + (d_.bcurve[(i + 1) * 5 + c] - d_.bcurve[i * 5 + c]) * t;
}

void HueTableEngine::node(int i, int j, float b, float out[5]) const {
    // nearest stored row/node (queries are gamut-clamped first, so this only touches the margin)
    while (j > 0 && d_.row_count[j] == 0) --j;
    while (j < d_.ny - 1 && d_.row_count[j] == 0) ++j;
    int di = i - static_cast<int>(d_.row_start[j]);
    if (di < 0) di = 0;
    if (di > static_cast<int>(d_.row_count[j]) - 1) di = static_cast<int>(d_.row_count[j]) - 1;
    const uint32_t k = d_.row_offset[j] + static_cast<uint32_t>(di);
    const uint16_t* v = d_.v254 + k * 5;
    const float bs = d_.bsat_centi[k] / 100.f;
    for (int c = 0; c < 5; ++c) {
        if (b >= bs) { out[c] = v[c]; continue; }
        const float fs = fv(bs, c);
        out[c] = fs > 0.f ? v[c] * fv(b, c) / fs : 0.f;
    }
}

void HueTableEngine::mapXY(float x, float y, float b, float out[5]) const {
    clampGamut(d_.gamut, x, y);
    const float fx = (x - d_.x0) / d_.step, fy = (y - d_.y0) / d_.step;
    int i = static_cast<int>(std::floor(fx)), j = static_cast<int>(std::floor(fy));
    if (i < 0) i = 0;
    if (j < 0) j = 0;
    if (i > d_.nx - 2) i = d_.nx - 2;
    if (j > d_.ny - 2) j = d_.ny - 2;
    const float tx = fx - i, ty = fy - j;
    float n00[5], n10[5], n01[5], n11[5];
    node(i, j, b, n00); node(i + 1, j, b, n10); node(i, j + 1, b, n01); node(i + 1, j + 1, b, n11);
    for (int c = 0; c < 5; ++c)
        out[c] = n00[c] * (1 - tx) * (1 - ty) + n10[c] * tx * (1 - ty) + n01[c] * (1 - tx) * ty + n11[c] * tx * ty;
}

void HueTableEngine::knotAt(int k, float b, float out[5]) const {
    const int lo0 = d_.knot_off[k], hi0 = d_.knot_off[k + 1];
    int lo = lo0, hi = hi0 - 1;
    // find bracketing levels
    int a = lo0;
    while (a < hi0 && d_.knot_levels[a] < b) ++a;
    if (a < hi0 && static_cast<float>(d_.knot_levels[a]) == b) { lo = hi = a; }
    else { hi = a < hi0 ? a : hi0 - 1; lo = a > lo0 ? a - 1 : lo0; }
    const uint16_t* vl = d_.knot_vals + lo * 5;
    const uint16_t* vh = d_.knot_vals + hi * 5;
    for (int c = 0; c < 5; ++c) {
        if (lo == hi) { out[c] = vl[c]; continue; }
        const float bl = d_.knot_levels[lo], bh = d_.knot_levels[hi];
        const float fl = fv(bl, c), fh = fv(bh, c);
        const float t = fh != fl ? (fv(b, c) - fl) / (fh - fl) : (b - bl) / (bh - bl);
        out[c] = vl[c] + (static_cast<float>(vh[c]) - vl[c]) * t;
    }
}

void HueTableEngine::mapMired(float m, float b, float out[5]) const {
    const uint16_t* ms = d_.mireds;
    const int n = d_.n_mireds;
    m = clampf(m, ms[0], ms[n - 1]);
    int k = 0;
    while (k < n && ms[k] < m) ++k;
    float v254[5];
    if (k < n && static_cast<float>(ms[k]) == m) {
        for (int c = 0; c < 5; ++c) v254[c] = d_.ct254[k * 5 + c];
    } else {
        const float t = (m - ms[k - 1]) / static_cast<float>(ms[k] - ms[k - 1]);
        for (int c = 0; c < 5; ++c)
            v254[c] = d_.ct254[(k - 1) * 5 + c] + (static_cast<float>(d_.ct254[k * 5 + c]) - d_.ct254[(k - 1) * 5 + c]) * t;
    }
    if (b >= 254.f) { for (int c = 0; c < 5; ++c) out[c] = v254[c]; return; }
    const uint16_t* kn = d_.knots;
    const int nk = d_.n_knots;
    int q = 0;
    while (q < nk && kn[q] < m) ++q;
    int lo, hi;
    if (q < nk && static_cast<float>(kn[q]) == m) { lo = hi = q; }
    else { hi = q < nk ? q : nk - 1; lo = q > 0 ? q - 1 : 0; }
    const float t = (hi == lo) ? 0.f : (m - kn[lo]) / static_cast<float>(kn[hi] - kn[lo]);
    float vl[5], vh[5], sl[5], sh[5];
    knotAt(lo, b, vl); knotAt(hi, b, vh); knotAt(lo, 254.f, sl); knotAt(hi, 254.f, sh);
    for (int c = 0; c < 5; ++c) {
        const float base = vl[c] * (1 - t) + vh[c] * t;
        const float s254 = sl[c] * (1 - t) + sh[c] * t;
        out[c] = s254 > 50.f ? base * v254[c] / s254 : base;
    }
}

void HueTableEngine::rgbToXY(float r, float g, float b, float& x, float& y) {
    auto lin = [](float v) {
        v = clampf(v, 0.f, 1.f);
        return v > 0.04045f ? std::pow((v + 0.055f) / 1.055f, 2.4f) : v / 12.92f;
    };
    r = lin(r); g = lin(g); b = lin(b);
    const float X = r * 0.664511f + g * 0.154324f + b * 0.162028f;
    const float Y = r * 0.283881f + g * 0.668433f + b * 0.047685f;
    const float Z = r * 0.000088f + g * 0.072310f + b * 0.986039f;
    const float s = X + Y + Z;
    if (s <= 0.f) { x = 0.3127f; y = 0.3290f; return; }  // black: D65 (brightness is 0 anyway)
    x = X / s; y = Y / s;
}

bool HueTableEngine::renderGradient(const GradientSet& set, const GradientScene& scene, float brightness,
                                    RawPixel* out, size_t n) const {
    const float bri = clampf(brightness, 0.f, 1.f);
    float hb = bri * 254.f;
    if (hb > 0.f && hb < 1.f) hb = 1.f;
    const int m = set.units;
    for (size_t k = 0; k < n; ++k) {
        if (bri <= 0.f || m == 0) { out[k] = RawPixel{}; continue; }
        // position in sample space, 0 = far end (first sample)
        const float p = (n > 1 && m > 1) ? static_cast<float>(n - 1 - k) / static_cast<float>(n - 1) * (m - 1) : 0.f;
        int i = static_cast<int>(p);
        if (i > m - 2) i = m > 1 ? m - 2 : 0;
        const float t = m > 1 ? p - i : 0.f;
        const uint16_t* a = scene.frame + i * 5;
        const uint16_t* b = scene.frame + (m > 1 ? (i + 1) : i) * 5;
        for (int c = 0; c < 5; ++c) {
            const float v = (a[c] + (static_cast<float>(b[c]) - a[c]) * t) * fv(hb, c);
            out[k].set_channel(c, toU16(v));
        }
    }
    return true;
}

bool HueTableEngine::map(const ColorRequest& req, RawPixel& out) const {
    if (req.mode == ColorMode::kRaw) { out = req.raw; return true; }
    const float bri = clampf(req.brightness, 0.f, 1.f);
    if (bri <= 0.f) { out = RawPixel{}; return true; }
    float hb = bri * 254.f;
    if (hb < 1.f) hb = 1.f;
    float v[5];
    switch (req.mode) {
    case ColorMode::kXY: mapXY(req.x, req.y, hb, v); break;
    case ColorMode::kMired: mapMired(req.mired, hb, v); break;
    case ColorMode::kRGB16: {
        if (req.r == 0 && req.g == 0 && req.b == 0) { out = RawPixel{}; return true; }
        float x, y;
        rgbToXY(req.r / 65535.f, req.g / 65535.f, req.b / 65535.f, x, y);
        mapXY(x, y, hb, v);
        break;
    }
    default: return false;
    }
    for (int c = 0; c < 5; ++c) out.set_channel(c, toU16(v[c]));
    return true;
}

}  // namespace hue_strip
