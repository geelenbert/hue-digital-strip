// SPDX-License-Identifier: MIT
// hue-digital-strip — calibration-table colour engine ("hue-table-v1").
//
// Reproduces the channel values a genuine Hue controller sends for a strip type,
// from tables measured with hue-strip-research (see docs/profiles.md):
//   xy   : v(xy,b) = v254(xy) * f_c(b) / f_c(bsat(xy)) for b < bsat, else v254(xy)
//          v254 / bsat on a regular xy grid (bilinear), requests outside the
//          gamut are clamped to the nearest gamut point first.
//   mired: per-mired table at full brightness + (knot x level) grid; levels are
//          interpolated along the dimming curve f_c.
//   RGB  : converted to xy with the Philips wide-gamut D65 matrix after sRGB
//          linearisation (the same conversion Home Assistant uses), then xy.
// Brightness: relative 0..1 maps to Hue brightness b = 254 * brightness (min 1).
#pragma once

#include <cstdint>

#include "hue_strip/color_engine.h"
#include "hue_strip/profile.h"

namespace hue_strip {

struct HueTableData {
    float gamut[3][2];
    const float* bcurve;          // 255 x 5, f_c(b), f(254) = 1
    float x0, y0, step;
    uint16_t nx, ny;
    // Row-compact grid: row j stores nodes i = row_start[j] .. row_start[j] + row_count[j] - 1
    // (nodes inside gamut C plus a two-node margin) at v254[(row_offset[j] + i - row_start[j]) * 5].
    const uint16_t* row_start;
    const uint16_t* row_count;
    const uint32_t* row_offset;
    const uint16_t* v254;         // stored nodes * 5
    const uint16_t* bsat_centi;   // stored nodes, brightness*100 at which the frame freezes (25400 = never)
    uint16_t n_mireds;
    const uint16_t* mireds;       // ascending
    const uint16_t* ct254;        // n_mireds*5
    uint16_t n_knots;
    const uint16_t* knots;        // ascending mired knots with a brightness table
    const uint16_t* knot_off;     // n_knots+1 offsets into knot_levels
    const uint8_t* knot_levels;   // ascending brightness levels per knot
    const uint16_t* knot_vals;    // 5 per level
};

class HueTableEngine final : public ColorEngine {
public:
    HueTableEngine(const HueTableData& data, const char* id) : d_(data), id_(id) {}
    bool map(const ColorRequest& req, RawPixel& out) const override;
    const char* id() const override { return id_; }

    // Building blocks (public for tests and integrations).
    void mapXY(float x, float y, float hue_bri, float out[5]) const;
    void mapMired(float mired, float hue_bri, float out[5]) const;
    static void rgbToXY(float r, float g, float b, float& x, float& y);
    // Render a measured gradient scene onto n units (unit 0 nearest the controller):
    // resampled linearly along the strip, each channel dimmed with its dimming curve.
    // brightness: relative 0..1 (0 = off).
    bool renderGradient(const GradientSet& set, const GradientScene& scene, float brightness, RawPixel* out,
                        size_t n) const override;

private:
    float fv(float b, int c) const;
    void node(int i, int j, float b, float out[5]) const;
    void knotAt(int k, float b, float out[5]) const;

    const HueTableData& d_;
    const char* id_;
};

}  // namespace hue_strip
