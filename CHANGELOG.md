# Changelog

All notable changes follow [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added
- Protocol layer `hue-digital-v1`: N units × 5 × 16-bit big-endian + verbatim 6-byte tail;
  encoder/decoder verified against 13 frames captured from a genuine OmniGlow controller.
- `RawPixel` (5 × uint16), `ColorEngine` interface with raw-only and an explicitly
  non-Hue generic RGBCCT engine.
- Profile system (protocol / colour / strip) generated from JSON exported by
  `hue-strip-research`, with provenance.
- `HueStrip` API without dynamic allocation; `MockTransport`.
- EXPERIMENTAL `Esp32RmtTransport` (compiles with ESP-IDF v5.5.6 for esp32c6, untested on hardware).
- Host tests (ASan/UBSan), ESP-IDF example, CI.
