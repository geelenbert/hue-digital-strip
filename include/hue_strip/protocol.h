// SPDX-License-Identifier: MIT
// hue-digital-strip — protocol layer: physical channel values -> frame bytes.
//
// The protocol layer performs NO colour conversion and NO brightness
// correction. It only serialises channel values into a frame.
#pragma once

#include <cstddef>
#include <cstdint>

#include "hue_strip/pixel.h"

namespace hue_strip {

enum class Evidence : uint8_t {
    kVerified,      // reproduced by our own captures / golden vectors
    kObserved,      // seen in captures, not yet systematically tested
    kAssumption,    // working assumption needed to proceed
    kHypothesis,    // unverified (e.g. carried over from upstream notes)
};

// Line coding: one bit per fixed-length slot, high pulse first, idle low.
struct BitTiming {
    uint32_t slot_ns;     // bit period
    uint32_t t0h_ns;      // high time for a 0 bit
    uint32_t t1h_ns;      // high time for a 1 bit
    uint32_t reset_us;    // minimum idle low between frames
    Evidence evidence;
};

// Describes how a strip receives data. Field values come from profile JSON
// (profiles/protocols/*.json) through tools/gen_profiles.py.
struct ProtocolProfile {
    const char* id;                 // e.g. "hue-digital-v1"
    const char* version;            // profile version
    uint8_t channels_per_unit;      // observed: 5
    uint8_t bytes_per_channel;      // observed: 2
    bool big_endian;                // observed: MSB first, high byte first
    const uint8_t* channel_order;   // RawPixel channel index per wire position
    const uint8_t* tail;            // bytes after the last unit (meaning unknown, preserved verbatim)
    uint8_t tail_len;
    BitTiming timing;
    uint16_t max_units;             // upper bound accepted by the encoder (not a strip property)
    Evidence layout_evidence;
};

// Frame size in bytes for `units` units, or 0 if units exceeds max_units.
size_t frame_size(const ProtocolProfile& p, size_t units);

// Encode `units` pixels into `out`. Returns bytes written, 0 on error
// (buffer too small, units out of range, unsupported layout).
size_t encode_frame(const ProtocolProfile& p, const RawPixel* px, size_t units,
                    uint8_t* out, size_t out_cap);

// Decode a frame produced by the same protocol. Returns the number of units,
// or -1 if the length does not match units*unit_bytes + tail_len, or the tail
// differs from the profile tail (when check_tail is true).
long decode_frame(const ProtocolProfile& p, const uint8_t* frame, size_t len,
                  RawPixel* px, size_t px_cap, bool check_tail = true);

}  // namespace hue_strip
