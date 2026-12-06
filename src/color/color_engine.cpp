// SPDX-License-Identifier: MIT
#include "hue_strip/color_engine.h"

#include <cmath>

namespace hue_strip {

namespace {
uint16_t scale(uint16_t v, float f) {
    if (f <= 0.f) return 0;
    if (f >= 1.f) return v;
    const float r = static_cast<float>(v) * f + 0.5f;
    return r >= 65535.f ? 65535 : static_cast<uint16_t>(r);
}
float clamp01(float f) { return f < 0.f ? 0.f : (f > 1.f ? 1.f : f); }
}  // namespace

bool RawColorEngine::map(const ColorRequest& req, RawPixel& out) const {
    if (req.mode != ColorMode::kRaw) return false;
    out = req.raw;
    return true;
}

bool GenericRgbcctEngine::map(const ColorRequest& req, RawPixel& out) const {
    switch (req.mode) {
    case ColorMode::kRaw:
        out = req.raw;
        return true;
    case ColorMode::kRGB16: {
        const float f = std::pow(clamp01(req.brightness), 2.2f);
        RawPixel p;
        p.red = scale(req.r, f);
        p.green = scale(req.g, f);
        p.blue = scale(req.b, f);
        out = p;
        return true;
    }
    case ColorMode::kMired: {
        if (warm_ <= cold_) return false;
        float t = (static_cast<float>(req.mired) - cold_) / static_cast<float>(warm_ - cold_);
        t = clamp01(t);
        const float f = std::pow(clamp01(req.brightness), 2.2f);
        RawPixel p;
        p.warm_white = scale(65535, t * f);
        p.cold_white = scale(65535, (1.f - t) * f);
        out = p;
        return true;
    }
    case ColorMode::kXY:
    default:
        return false;
    }
}

}  // namespace hue_strip
