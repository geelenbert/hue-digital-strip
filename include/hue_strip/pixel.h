// SPDX-License-Identifier: MIT
// hue-digital-strip — physical channel representation.
#pragma once

#include <cstdint>

namespace hue_strip {

// One addressable unit (one strip section) as physical channel values.
//
// STATUS: proposed abstraction. Five 16-bit channels per unit are observed in
// captures of a Hue OmniGlow controller (hue-strip-research, 2026-12-06). The
// channel *semantics* (red, green, blue, warm white, cold white) are a working
// hypothesis taken from fortun8te/philips-hue-omniglow-protocol and are
// consistent with, but not proven by, our captures. Effective resolution is
// not yet validated.
struct RawPixel {
    uint16_t red = 0;
    uint16_t green = 0;
    uint16_t blue = 0;
    uint16_t warm_white = 0;
    uint16_t cold_white = 0;

    static constexpr int kChannels = 5;

    uint16_t channel(int i) const {
        switch (i) {
        case 0: return red;
        case 1: return green;
        case 2: return blue;
        case 3: return warm_white;
        default: return cold_white;
        }
    }
    void set_channel(int i, uint16_t v) {
        switch (i) {
        case 0: red = v; break;
        case 1: green = v; break;
        case 2: blue = v; break;
        case 3: warm_white = v; break;
        default: cold_white = v; break;
        }
    }
    bool operator==(const RawPixel& o) const {
        return red == o.red && green == o.green && blue == o.blue &&
               warm_white == o.warm_white && cold_white == o.cold_white;
    }
    bool operator!=(const RawPixel& o) const { return !(*this == o); }
};

}  // namespace hue_strip
