// SPDX-License-Identifier: MIT
// hue-digital-strip — "hue-dimgrid-v1" colour engine for the Hue gradient lightstrip (LCX004).
//
// This controller does not dim proportionally (hue-strip-research, sessions G1-G4):
// below the clamp the channel mix drifts with brightness, and once a channel reaches
// 65535 the controller moves linearly to a separate maximum-luminance mix (the frame at
// brightness 254) and freezes there. Model for xy requests, Hue brightness b = 1..254:
//   F(b)      common dimming curve, F(128) = 1
//   R(xy)     measured frame at b = 128 (0.01 grid)
//   E(xy, L)  deviation from proportional dimming at measured levels L (0.025 grid),
//             linear in b between levels, E(xy, 128) = 0
//   v         = (R + E) * F(b)
//   clamp     if max(v) >= 65535: from the frame where a channel first reaches 65535,
//             linearly towards V(xy) (the 254 frame, 0.005 grid) so that the luminance
//             follows the target; V itself once the target exceeds it; b = 254 -> V.
// Colour temperature and gradient scenes use the per-mired tables of a HueTableEngine.
#pragma once

#include <cstdint>

#include "hue_strip/color_engine.h"
#include "hue_strip/table_engine.h"

namespace hue_strip {

// Regular grid stored row-compact (nodes inside the gamut plus a margin), 5 values per node.
struct HueGrid {
    float step;
    uint16_t nx, ny;
    const uint16_t* row_start;
    const uint16_t* row_count;
    const uint32_t* row_offset;
    const uint16_t* u16;   // unsigned values (fine, ref), or nullptr
    const int16_t* i16;    // signed values (deviation grids), or nullptr
    float scale;           // value = stored * scale
};

struct HueDimGridData {
    float gamut[3][2];
    float x0, y0;           // origin of all grids
    const float* F;         // 255 values, F(128) = 1
    float lum[5];           // relative luminance per channel count (channel model)
    HueGrid fine;           // V: frame at 254
    HueGrid ref;            // R: frame at ref_level
    uint8_t ref_level;      // 128
    uint8_t n_levels;       // deviation levels (ascending, without ref_level)
    const uint8_t* levels;
    const HueGrid* dev;     // n_levels grids
};

class HueDimGridEngine final : public ColorEngine {
public:
    HueDimGridEngine(const HueDimGridData& data, const HueTableEngine& ct, const char* id)
        : d_(data), ct_(ct), id_(id) {}
    bool map(const ColorRequest& req, RawPixel& out) const override;
    const char* id() const override { return id_; }
    // Scenes with points (measured rule, hue-strip-research G3/G6): target luminance
    // t = Y_uncapped * F(b) / F(254). A unit whose t reaches the luminance Yc of its measured
    // full-brightness frame sends that frame; otherwise mapXY(x, y, b_t) with b_t giving t,
    // plus the frame's residual against the uniform-colour model scaled by t / Yc.
    // Scenes without points: the per-channel dimming of the CT table engine.
    bool renderGradient(const GradientSet& set, const GradientScene& scene, float brightness, RawPixel* out,
                        size_t n) const override;

    // xy request at Hue brightness hue_bri (1..254) -> channel values (float counts).
    void mapXY(float x, float y, float hue_bri, float out[5]) const;
    void mapMired(float mired, float hue_bri, float out[5]) const { ct_.mapMired(mired, hue_bri, out); }

private:
    void unclamped(float x, float y, float b, float out[5]) const;
    void dev(float x, float y, float b, float out[5]) const;
    float lum(const float v[5]) const;
    float briForLum(float x, float y, float target) const;

    const HueDimGridData& d_;
    const HueTableEngine& ct_;
    const char* id_;
};

}  // namespace hue_strip
