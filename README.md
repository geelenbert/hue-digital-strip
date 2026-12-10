# hue-digital-strip

Shared, platform-independent C++ library for driving digitally addressable
Philips Hue LED strips (OmniGlow, Flux, …) without the original controller —
the common core for future WLED and ESPHome integrations.

> **Independent community project.** Not affiliated with or endorsed by
> Philips Hue or Signify. **Experimental**, but verified on hardware: an ESP32
> running this library drives a Hue Flux strip with frames bit-identical to the
> genuine controller's calibration (2026-12-10).

## What it does

It reproduces what a genuine Hue controller sends to its strip:

```
colour request (CIE xy / mired / RGB) + brightness
  → measured calibration table of the strip type (OmniGlow, Flux)
  → per-channel dimming curve, brightness clamp
  → 5 × 16-bit channel values per segment → frame (+ controller tail) → RMT
```

The tables were measured on genuine controllers in
[hue-strip-research](https://github.com/geelenbert/hue-strip-research). That repository
explains how the colours are made, with figures:
[docs/colour-model.md](https://github.com/geelenbert/hue-strip-research/blob/research/s1-analysis/docs/colour-model.md).

## Status

| Feature | State |
|---|---|
| Frame encoding `hue-digital-v1` | verified against 13 captured frames (golden tests) and on hardware |
| Hue colour mapping, OmniGlow (`hue-omniglow-table`) | measured table; held-out p95 0.3–1.4 % of full scale |
| Hue colour mapping, Flux (`hue-flux-table`) | measured table; held-out p95 0.3–0.8 % of full scale |
| xy, colour temperature (50–1000 mired), RGB → xy | implemented; C++ matches the Python reference within 0.05 counts |
| Hue gradient scenes (75 per type) | measured frames, resampled to any length (`renderGradient`) |
| Raw channel mode | implemented |
| ESP32 RMT transport | verified on an ESP32 (Gledopto GL-C-017WL-D) with 9–24 units; long frames (80 units) can glitch without DMA |
| Custom gradients (colour points) | model known (evenly spaced points, linear in xy); not in the library yet |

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
strip.setXY(0, 0.6915f, 0.3083f);                   // Hue red through the calibration table
strip.setCCT(1, 2700);                              // 2700 K
strip.show();
```

Gradient scenes:

```cpp
const auto* cp = strip.profile().color;
const auto* scene = hue_strip::find_gradient_scene(*cp, "blossom");
static_cast<const hue_strip::HueTableEngine*>(cp->engine)
    ->renderGradient(*cp->gradients, *scene, /*brightness*/ 1.0f, px, 24);
strip.show();
```

Profiles: `hue-omniglow` (125 mm segments) and `hue-flux` (166 mm segments). One unit is
one cuttable segment.

**Electrical safety:** drive DATA with 5 V logic (non-inverted, idle low) and a common
ground. Never drive DATA while an original Hue controller is connected to it. Some
controller boards switch the strip supply separately; the Gledopto GL-C-017WL-D uses
GPIO18, high = on.

Docs: [architecture](docs/architecture.md) · [profiles & pipeline](docs/profiles.md) · [changelog](CHANGELOG.md)

License: MIT. Protocol knowledge builds on own captures and on observations
published in [fortun8te/philips-hue-omniglow-protocol](https://github.com/fortun8te/philips-hue-omniglow-protocol)
(no code copied; that repository has no license).
