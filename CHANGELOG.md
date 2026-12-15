# Changelog

## Unreleased
- Hue gradient lightstrip (LCX004): strip profile `hue-gradient`, protocol
  `hue-digital-gradient-v1` (1-byte tail `00`), colour profile `hue-gradient-table` with the
  new `HueDimGridEngine` (engine `hue_dimgrid`: brightness-dependent mix, clamp transition
  to the maximum mix), 75 scenes with points for non-proportional scene dimming
  (hue-strip-research G1–G6).
- `ColorEngine::renderGradient` is virtual (no cast to a concrete engine needed);
  `GradientScene::points` (optional).
- Generator: dimgrid tables row-compacted to the cells that touch the gamut;
  `HUE_STRIP_EXCLUDE_HUE_GRADIENT_TABLE` leaves the type out (~250 KB).
- `HueTableEngine` (`hue_table` colour engine): measured calibration tables per strip
  type; xy, mired and RGB (Philips wide-gamut conversion) requests; brightness clamp
  rule; no allocation.
- `hue-omniglow-table` v0.1.0 generated from hue-strip-research S1–S8; strip profile
  `hue-omniglow` 0.2.0 uses it. `hue-flux`: segment length 166 mm.
- Generator emits flash tables and reference test vectors (Python reference engine).
- `hue-flux-table` v0.1.0 (Flux, sessions F1+F2); `hue-flux` uses it, 166 mm segments.
- Hue gradient scenes: 75 measured scenes per type (`GradientSet`, `find_gradient_scene`,
  `HueTableEngine::renderGradient`).
- Verified on hardware: ESP32 + Flux strip, frames match the calibration, power matches the
  genuine controller.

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
