# Architecture

```text
 integration (WLED bus / ESPHome light)        <- no colour or protocol logic
        │  ColorRequest (RGB16 / XY / mired / raw) + brightness
        ▼
 HueStrip ──► ColorEngine (from ColorProfile)  <- brightness, gamma, white extraction: ONLY here
        │  RawPixel[units]  (5 × uint16 physical channels)
        ▼
 Protocol layer (ProtocolProfile)              <- serialisation only, no colour math
        │  frame bytes (units × 10 + tail)
        ▼
 Transport (RMT / SPI / mock / host adapters)  <- timing, reset gap, hardware
```

## Layers

| Layer | Files | Portable | Status |
|---|---|---|---|
| Protocol | `include/hue_strip/protocol.h`, `src/protocol/` | yes | layout verified against captures |
| Colour | `color_engine.h`, `table_engine.h`, `src/color/` | yes | measured calibration tables (`hue_table`), raw, generic |
| Profiles | `profile.h`, `profiles/*.json`, generated `src/profiles/` | yes | experimental |
| Core API | `strip.h`, `src/core/` | yes | host-tested |
| Transport | `transport.h` (+ `esp32_rmt_transport.h`) | mock: yes; RMT: ESP-IDF | RMT experimental, untested on hardware |

The portable core builds on Linux with CMake and has no ESP-IDF dependency.
ESP-specific code is only compiled when `ESP_PLATFORM` is defined.

## Rules

- The protocol layer never transforms values. Unknown frame fields (the 6-byte
  tail) are carried verbatim from the profile.
- Brightness, gamma and white extraction happen once, in the colour engine.
  Integrations must disable their own gamma/white handling for Hue outputs.
- Raw mode bypasses colour mapping and brightness entirely.
- No allocation during rendering: callers provide pixel and frame buffers.
- Multiple `HueStrip` instances with different profiles and transports can coexist.

## Evidence levels

Every protocol property carries an evidence note in its profile JSON:
verified (reproduced by golden vectors), observed, assumption, or hypothesis.
See `profiles/protocols/hue-digital-v1.json`.

## Known gaps

- Hue colour mapping: `hue-omniglow-table` v0.1.0 reproduces the measured OmniGlow
  calibration (held-out p95 0.3–1.4 % FS, max ~7 % next to the warm-white primary and
  ~1 % at the gamut corners, where a 0.005 grid is coarse). Flux table pending.
  Gradient scenes: measured frames per type (`renderGradient`). hs mode and effects are
  handled by the integration.
- Line timing for transmission is taken from upstream measurements and our
  sniffer through a divider; driving a strip from this library is untested.
- Flux: captured (24 units on 4 m, 166 mm segments, controller-specific tail); table pending.
- Arduino IDE library format (headers under `src/`) is not supported yet;
  PlatformIO uses `library.json` (`includeDir: include`).
