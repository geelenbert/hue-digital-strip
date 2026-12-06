# hue-digital-strip

Shared, platform-independent C++ library for driving digitally addressable
Philips Hue LED strips (OmniGlow, Flux, …) without the original controller —
the common core for future WLED and ESPHome integrations.

> **Independent community project.** Not affiliated with or endorsed by
> Philips Hue or Signify. **Experimental**: the frame encoding reproduces frames
> captured from a genuine OmniGlow controller byte-for-byte, but driving a strip
> from this library has **not** been tested yet, and the Hue colour mapping is
> still being measured.

## Status (v0.1.0-dev)

| Feature | State |
|---|---|
| Frame encoding `hue-digital-v1` | verified against 13 captured frames (golden tests) |
| Raw channel mode | implemented, host-tested |
| Hue colour mapping (XY / brightness / CCT) | not yet — measurements running in [hue-strip-research](https://github.com/geelenbert/hue-strip-research) |
| Generic RGB+CCT mapping | experimental placeholder, **not** Hue colours |
| ESP32 RMT transport | compiles (ESP-IDF v5.5.6, esp32c6); untested on hardware |
| Flux | profile placeholder; no capture yet |

## Quick start (host)

```sh
cmake -S . -B build -G Ninja && cmake --build build && ./build/hue_strip_tests
./build/host_raw
```

ESP-IDF: add this repository as a component (see `examples/esp_idf_raw`).
PlatformIO: `lib_deps = https://github.com/geelenbert/hue-digital-strip.git#<tag>`.

```cpp
#include "hue_strip/strip.h"
static hue_strip::RawPixel px[24];
static uint8_t frame[24 * 10 + 6];
hue_strip::HueStrip strip(*hue_strip::find_strip_profile("hue-omniglow"), transport, 24, px, frame, sizeof(frame));
strip.begin();
strip.fillRaw({0xFED9, 0x00B1, 0, 0x01AD, 0});   // a captured "red" unit
strip.show();
```

**Electrical safety:** the strip DATA input expects ~5 V logic; use a suitable
level shifter, a common ground, and never drive DATA while an original Hue
controller is connected to it.

Docs: [architecture](docs/architecture.md) · [profiles & pipeline](docs/profiles.md) · [changelog](CHANGELOG.md)

License: MIT. Protocol knowledge builds on own captures and on observations
published in [fortun8te/philips-hue-omniglow-protocol](https://github.com/fortun8te/philips-hue-omniglow-protocol)
(no code copied; that repository has no license).
