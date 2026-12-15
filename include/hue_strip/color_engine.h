// SPDX-License-Identifier: MIT
// hue-digital-strip — colour engine: requested colour -> physical channel values.
//
// Brightness, gamma and white extraction are applied HERE ONLY. Integrations
// (WLED, ESPHome) must pass linear-intent inputs and disable their own gamma /
// white extraction for these outputs, or use raw mode.
#pragma once

#include <cstdint>

#include <cstddef>

#include "hue_strip/pixel.h"

namespace hue_strip {

struct GradientSet;
struct GradientScene;

enum class ColorMode : uint8_t { kRaw, kRGB16, kXY, kMired };

struct ColorRequest {
    ColorMode mode = ColorMode::kRaw;
    // kRGB16: 16-bit RGB intent (0..65535 per component), no gamma applied by caller.
    uint16_t r = 0, g = 0, b = 0;
    // kXY: CIE 1931 chromaticity.
    float x = 0.f, y = 0.f;
    // kMired: correlated colour temperature in mired.
    uint16_t mired = 0;
    // Relative brightness 0..1 for kRGB16/kXY/kMired. Ignored for kRaw.
    float brightness = 1.f;
    // kRaw: physical channel values, bypass everything.
    RawPixel raw;

    static ColorRequest Raw(const RawPixel& p) { ColorRequest c; c.mode = ColorMode::kRaw; c.raw = p; return c; }
    static ColorRequest RGB(uint16_t r, uint16_t g, uint16_t b, float bri = 1.f) {
        ColorRequest c; c.mode = ColorMode::kRGB16; c.r = r; c.g = g; c.b = b; c.brightness = bri; return c;
    }
    static ColorRequest RGB8(uint8_t r, uint8_t g, uint8_t b, float bri = 1.f) {
        return RGB(static_cast<uint16_t>(r * 257u), static_cast<uint16_t>(g * 257u), static_cast<uint16_t>(b * 257u), bri);
    }
    static ColorRequest XY(float x, float y, float bri) { ColorRequest c; c.mode = ColorMode::kXY; c.x = x; c.y = y; c.brightness = bri; return c; }
    static ColorRequest Mired(uint16_t m, float bri) { ColorRequest c; c.mode = ColorMode::kMired; c.mired = m; c.brightness = bri; return c; }
    static ColorRequest Kelvin(uint32_t k, float bri) { return Mired(k ? static_cast<uint16_t>((1000000u + k / 2) / k) : 0, bri); }
};

class ColorEngine {
public:
    virtual ~ColorEngine() = default;
    // Map a request to channel values. Returns false if the mode is not supported
    // by this engine (out is left unchanged).
    virtual bool map(const ColorRequest& req, RawPixel& out) const = 0;
    virtual const char* id() const = 0;
    // Render a measured gradient scene of this strip type onto n units (unit 0 nearest the
    // controller), brightness relative 0..1. Returns false if the engine has no scene support.
    virtual bool renderGradient(const GradientSet& /*set*/, const GradientScene& /*scene*/, float /*brightness*/,
                                RawPixel* /*out*/, size_t /*n*/) const {
        return false;
    }
};

// Raw only: everything else is rejected. Used for reverse engineering.
class RawColorEngine final : public ColorEngine {
public:
    bool map(const ColorRequest& req, RawPixel& out) const override;
    const char* id() const override { return "raw"; }
};

// EXPERIMENTAL generic mapping. NOT the Philips Hue mapping. Provided so the
// library is usable before Hue profiles exist:
//   RGB16 -> R/G/B scaled by brightness^2.2, no white extraction;
//   mired -> linear warm/cold split between mired_cold..mired_warm;
//   XY    -> not supported (returns false) until a fitted profile exists.
class GenericRgbcctEngine final : public ColorEngine {
public:
    GenericRgbcctEngine(uint16_t mired_cold = 153, uint16_t mired_warm = 500)
        : cold_(mired_cold), warm_(mired_warm) {}
    bool map(const ColorRequest& req, RawPixel& out) const override;
    const char* id() const override { return "generic-rgbcct-experimental"; }

private:
    uint16_t cold_, warm_;
};

}  // namespace hue_strip
