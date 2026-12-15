# Profiles and generation pipeline

```text
genuine Hue controller → passive captures (hue-strip-research, raw NDJSON + SHA-256)
  → decoder → dataset (results.jsonl) → model fitting → independent validation
  → profiles/*.json (hue-strip-research, source of truth)
  → tools/export_profile.py  → hue-digital-strip/profiles/ (+ PROVENANCE.json)
  → tools/gen_profiles.py    → src/profiles/generated_profiles.cpp (do not edit)
```

Golden frames follow the same route: `hue-strip-research/tools/export_fixtures.py`
→ `tests/fixtures/*_frames.json` → `tests/fixtures/golden_frames.inc`.

CI runs `tools/gen_profiles.py --check`, so generated files can never drift
from their JSON.

## Schema (schema_version 1)

Common: `schema_version` (1), `kind`, `id`, `version` (semver), `status`
(`experimental` | `validated` | `deprecated`).

| kind | required fields |
|---|---|
| protocol | `channels_per_unit` (1–5), `bytes_per_channel` (1/2), `byte_order` (big/little), `channel_order` (subset of red, green, blue, warm_white, cold_white), `tail_hex`, `timing` {`slot_ns`, `t0h_ns`, `t1h_ns`, `reset_us`; t0h < t1h < slot}, `max_units`, `evidence` {per-property notes} |
| color | `engine` (`raw` \| `generic_rgbcct` \| `hue_table` \| `hue_dimgrid`), `params`, `table`, `dimgrid`, `gradients`, `dataset`, `limitations` |
| strip | `protocol` (id), `color` (id), `segment_length_mm`, `products` [..], `controller_firmware`, `limitations` |

The validator is `tools/gen_profiles.py` (no external dependencies).
A released profile must also name its measurement dataset, calibration method
and validation results (enforced once the first fitted profile exists).

## Calibration tables (`hue_table`, schema hue-table-v1)

`profiles/tables/<id>.json` is exported by hue-strip-research
`tools/build_color_profile.py`. Contents:

- `brightness_curve[b][c]`: per-channel dimming curve f_c(b), b = 0..254, f(254) = 1.
- `xy_grid`: `v254` channel values at full brightness on a regular xy grid
  (step 0.005), and `bsat`: the brightness at which the largest channel reaches
  65535 and the controller freezes the frame (254 = never). Points outside gamut C
  hold the value of the nearest gamut point.
- `ct`: per-mired values at full brightness and a (mired knot × brightness level)
  grid.

`tools/gen_profiles.py` turns each table into `src/profiles/generated_table_<id>.cpp`
and writes reference vectors (`tests/fixtures/table_vectors.inc`) from a Python
port of the engine; the host tests require the C++ engine to match within 2 counts.

### Flash size and selecting strip types

The xy grid is stored row-compact: only nodes inside gamut C plus a two-node margin,
about half of the full grid. Each strip type costs about 160 KB of flash (table plus
gradient scenes). Leave a type out with a build flag. Strips of that type then fall back
to the raw profile (frames stay valid, but there is no colour mapping):

```
-D HUE_STRIP_EXCLUDE_HUE_FLUX_TABLE       # build without the Flux table
-D HUE_STRIP_EXCLUDE_HUE_OMNIGLOW_TABLE   # build without the OmniGlow table
```

## Dimgrid tables (`hue_dimgrid`, schema hue-dimgrid-v1)

Used by the gradient lightstrip, whose controller does not dim proportionally. The `dimgrid`
file holds:
- the common curve `F` (F(128) = 1) and luminance weights per channel;
- `fine`: the 254 frame, 0.005 grid;
- `ref`: the frame at 128, 0.005 grid;
- `coarse`: deviations at measured levels, 0.025 grid.

All grids are stored row-compact (the nodes of cells that touch gamut C). The `table` file
supplies the colour-temperature tables and the dimming curve for scenes without points.
Python reference: `RefDimGrid` in `tools/gen_profiles.py`.
