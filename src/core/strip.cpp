// SPDX-License-Identifier: MIT
#include "hue_strip/strip.h"

namespace hue_strip {

namespace {
const RawColorEngine kRawEngine;
}

HueStrip::HueStrip(const StripProfile& profile, Transport& transport, size_t units,
                   RawPixel* pixels, uint8_t* frame_buf, size_t frame_cap)
    : profile_(profile), transport_(transport), units_(units), pixels_(pixels),
      frame_(frame_buf), frame_cap_(frame_cap),
      engine_(profile.color && profile.color->engine ? profile.color->engine : &kRawEngine) {}

bool HueStrip::begin() {
    if (!profile_.protocol || !pixels_ || !frame_) return false;
    const size_t need = frame_size(*profile_.protocol, units_);
    if (need == 0 || need > frame_cap_) return false;
    for (size_t i = 0; i < units_; ++i) pixels_[i] = RawPixel{};
    begun_ = transport_.begin(profile_.protocol->timing);
    return begun_;
}

bool HueStrip::setRaw(size_t i, const RawPixel& p) {
    if (i >= units_) return false;
    pixels_[i] = p;
    return true;
}

void HueStrip::fillRaw(const RawPixel& p) {
    for (size_t i = 0; i < units_; ++i) pixels_[i] = p;
}

bool HueStrip::setColor(size_t i, const ColorRequest& req) {
    if (i >= units_) return false;
    if (req.mode == ColorMode::kRaw) {
        pixels_[i] = req.raw;
        return true;
    }
    ColorRequest r = req;
    r.brightness = req.brightness * brightness_;
    return engine_->map(r, pixels_[i]);
}

bool HueStrip::setRGB(size_t i, uint8_t r, uint8_t g, uint8_t b) {
    return setColor(i, ColorRequest::RGB8(r, g, b));
}

bool HueStrip::fillRGB(uint8_t r, uint8_t g, uint8_t b) {
    bool ok = true;
    for (size_t i = 0; i < units_; ++i) ok = setRGB(i, r, g, b) && ok;
    return ok;
}

bool HueStrip::setXY(size_t i, float x, float y) { return setColor(i, ColorRequest::XY(x, y, 1.f)); }
bool HueStrip::setCCT(size_t i, uint32_t kelvin) { return setColor(i, ColorRequest::Kelvin(kelvin, 1.f)); }

bool HueStrip::show() {
    if (!begun_) return false;
    const size_t n = encode_frame(*profile_.protocol, pixels_, units_, frame_, frame_cap_);
    if (n == 0) return false;
    last_len_ = n;
    return transport_.send(frame_, n);
}

}  // namespace hue_strip
