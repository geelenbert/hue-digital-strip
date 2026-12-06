// SPDX-License-Identifier: MIT
// hue-digital-strip — public API.
//
//   static hue_strip::RawPixel buf[24];
//   static uint8_t frame[24 * 10 + 16];
//   hue_strip::HueStrip strip(*hue_strip::find_strip_profile("hue-omniglow"),
//                             transport, 24, buf, frame, sizeof(frame));
//   strip.begin();
//   strip.setRaw(0, {0xFED9, 0x00B1, 0, 0x01AD, 0});  // captured 'red' unit
//   strip.show();
#pragma once

#include <cstddef>
#include <cstdint>

#include "hue_strip/color_engine.h"
#include "hue_strip/pixel.h"
#include "hue_strip/profile.h"
#include "hue_strip/transport.h"

namespace hue_strip {

class HueStrip {
public:
    // No allocations: the caller provides the pixel buffer (units entries) and
    // a frame buffer of at least frame_size(protocol, units) bytes.
    HueStrip(const StripProfile& profile, Transport& transport, size_t units,
             RawPixel* pixels, uint8_t* frame_buf, size_t frame_cap);

    bool begin();

    size_t size() const { return units_; }
    const StripProfile& profile() const { return profile_; }

    // Global brightness 0..1 applied by the colour engine (not in raw mode).
    void setBrightness(float b) { brightness_ = b < 0.f ? 0.f : (b > 1.f ? 1.f : b); }
    float brightness() const { return brightness_; }

    // Override the colour engine (e.g. raw-only or a custom calibration).
    void setColorEngine(const ColorEngine* engine) { engine_ = engine; }

    // Raw mode: bypasses colour mapping, gamma and brightness.
    bool setRaw(size_t i, const RawPixel& p);
    void fillRaw(const RawPixel& p);

    bool setRGB(size_t i, uint8_t r, uint8_t g, uint8_t b);
    bool fillRGB(uint8_t r, uint8_t g, uint8_t b);
    bool setXY(size_t i, float x, float y);
    bool setCCT(size_t i, uint32_t kelvin);
    bool setColor(size_t i, const ColorRequest& req);

    const RawPixel& pixel(size_t i) const { return pixels_[i]; }

    // Encode and transmit the current pixels. Returns false on encode/transport error.
    bool show();
    size_t lastFrameSize() const { return last_len_; }

private:
    const StripProfile& profile_;
    Transport& transport_;
    size_t units_;
    RawPixel* pixels_;
    uint8_t* frame_;
    size_t frame_cap_;
    size_t last_len_ = 0;
    float brightness_ = 1.f;
    const ColorEngine* engine_;
    bool begun_ = false;
};

}  // namespace hue_strip
