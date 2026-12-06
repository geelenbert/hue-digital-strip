// SPDX-License-Identifier: MIT
// Host example: build a raw frame for a 24-unit OmniGlow strip and print it.
#include <cstdio>

#include "hue_strip/strip.h"

int main() {
    using namespace hue_strip;
    const StripProfile* profile = find_strip_profile("hue-omniglow");
    if (!profile) return 1;
    MockTransport transport;
    static RawPixel pixels[24];
    static uint8_t frame[24 * 10 + 6];
    HueStrip strip(*profile, transport, 24, pixels, frame, sizeof(frame));
    if (!strip.begin()) return 1;
    for (size_t i = 0; i < strip.size(); ++i) {
        // half red / half blue, raw channel values
        strip.setRaw(i, i < 12 ? RawPixel{65535, 0, 0, 0, 0} : RawPixel{0, 0, 65535, 0, 0});
    }
    strip.show();
    const auto& f = transport.frames().back();
    std::printf("%s v%s (%s): %zu bytes\n", profile->id, profile->version,
                profile->status == ProfileStatus::kValidated ? "validated" : "experimental", f.size());
    for (size_t i = 0; i < f.size(); ++i) std::printf("%02x%s", f[i], (i + 1) % 10 ? "" : "\n");
    std::printf("\n");
    return 0;
}
