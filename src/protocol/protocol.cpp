// SPDX-License-Identifier: MIT
#include "hue_strip/protocol.h"

#include <cstring>

namespace hue_strip {

namespace {
size_t unit_bytes(const ProtocolProfile& p) {
    return static_cast<size_t>(p.channels_per_unit) * p.bytes_per_channel;
}
bool layout_supported(const ProtocolProfile& p) {
    return p.channels_per_unit >= 1 && p.channels_per_unit <= RawPixel::kChannels &&
           (p.bytes_per_channel == 1 || p.bytes_per_channel == 2);
}
}  // namespace

size_t frame_size(const ProtocolProfile& p, size_t units) {
    if (!layout_supported(p) || units > p.max_units) return 0;
    return units * unit_bytes(p) + p.tail_len;
}

size_t encode_frame(const ProtocolProfile& p, const RawPixel* px, size_t units,
                    uint8_t* out, size_t out_cap) {
    const size_t need = frame_size(p, units);
    if (need == 0 || need > out_cap || (units && !px)) return 0;
    uint8_t* o = out;
    for (size_t u = 0; u < units; ++u) {
        for (uint8_t c = 0; c < p.channels_per_unit; ++c) {
            const int ch = p.channel_order ? p.channel_order[c] : c;
            const uint16_t v = px[u].channel(ch);
            if (p.bytes_per_channel == 2) {
                if (p.big_endian) { *o++ = static_cast<uint8_t>(v >> 8); *o++ = static_cast<uint8_t>(v); }
                else              { *o++ = static_cast<uint8_t>(v); *o++ = static_cast<uint8_t>(v >> 8); }
            } else {
                *o++ = static_cast<uint8_t>(v >> 8);  // 8-bit wire: top byte of the 16-bit value
            }
        }
    }
    if (p.tail_len) std::memcpy(o, p.tail, p.tail_len);
    return need;
}

long decode_frame(const ProtocolProfile& p, const uint8_t* frame, size_t len,
                  RawPixel* px, size_t px_cap, bool check_tail) {
    if (!layout_supported(p) || len < p.tail_len) return -1;
    const size_t body = len - p.tail_len;
    const size_t ub = unit_bytes(p);
    if (body % ub) return -1;
    const size_t units = body / ub;
    if (units > px_cap) return -1;
    if (check_tail && p.tail_len && std::memcmp(frame + body, p.tail, p.tail_len) != 0) return -1;
    const uint8_t* i = frame;
    for (size_t u = 0; u < units; ++u) {
        RawPixel r;
        for (uint8_t c = 0; c < p.channels_per_unit; ++c) {
            uint16_t v;
            if (p.bytes_per_channel == 2) {
                v = p.big_endian ? static_cast<uint16_t>((i[0] << 8) | i[1])
                                 : static_cast<uint16_t>((i[1] << 8) | i[0]);
                i += 2;
            } else {
                v = static_cast<uint16_t>(*i++ << 8);
            }
            r.set_channel(p.channel_order ? p.channel_order[c] : c, v);
        }
        px[u] = r;
    }
    return static_cast<long>(units);
}

}  // namespace hue_strip
