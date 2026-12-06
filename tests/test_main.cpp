// SPDX-License-Identifier: MIT
// Host unit tests (no external test framework).
#include <cstdio>
#include <cstring>
#include <vector>

#include "hue_strip/strip.h"

using namespace hue_strip;

static int g_pass = 0, g_fail = 0;
#define CHECK(c) do { if (c) { ++g_pass; } else { ++g_fail; std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

struct Golden { const char* file; const char* id; const char* protocol; const uint8_t* data; size_t len; };
#include "fixtures/golden_frames.inc"
static const Golden kGolden[] = { GOLDEN_OMNIGLOW_S1_FRAMES };

// Protocol regression: every captured frame decodes to units and re-encodes to
// exactly the captured bytes.
static void test_golden_roundtrip() {
    const ProtocolProfile* p = find_protocol_profile("hue-digital-v1");
    CHECK(p != nullptr);
    if (!p) return;
    for (const Golden& g : kGolden) {
        RawPixel px[256];
        long n = decode_frame(*p, g.data, g.len, px, 256);
        if (n <= 0) std::fprintf(stderr, "  golden %s did not decode\n", g.id);
        CHECK(n == 24);  // 3 m OmniGlow strip: 24 units observed
        std::vector<uint8_t> out(g.len + 16);
        size_t w = encode_frame(*p, px, static_cast<size_t>(n), out.data(), out.size());
        CHECK(w == g.len);
        CHECK(std::memcmp(out.data(), g.data, g.len) == 0);
    }
}

// Observed content checks on specific golden frames (values, not semantics).
static void test_golden_content() {
    const ProtocolProfile* p = find_protocol_profile("hue-digital-v1");
    for (const Golden& g : kGolden) {
        RawPixel px[256];
        long n = decode_frame(*p, g.data, g.len, px, 256);
        if (n <= 0) continue;
        bool uniform = true;
        for (long i = 1; i < n; ++i) uniform = uniform && px[i] == px[0];
        CHECK(uniform);  // all golden states are single-colour states
        if (std::strcmp(g.id, "B1_bri:red@254") == 0) {
            // Captured value; identical to the 'Red (hs 0,100)' unit published upstream
            // (fortun8te PROTOCOL_V2 §4) from a different controller.
            CHECK(px[0].red == 0xFED9 && px[0].green == 0x00B1 && px[0].blue == 0 && px[0].warm_white == 0x01AD && px[0].cold_white == 0);
        }
        if (std::strcmp(g.id, "B1_bri:ct250@254") == 0) {  // also identical to upstream '4000 K'
            CHECK(px[0].red == 0 && px[0].green == 0x204F && px[0].blue == 0 && px[0].warm_white == 0x8562 && px[0].cold_white == 0x7663);
        }
        if (std::strcmp(g.id, "B1_bri:red@1") == 0) {
            CHECK(px[0].red == 273 && px[0].warm_white == 2);
        }
    }
    // red@1 and red@2 were captured byte-identical (device brightness floor or request mapping).
    const Golden *a = nullptr, *b = nullptr;
    for (const Golden& g : kGolden) {
        if (!std::strcmp(g.id, "B1_bri:red@1")) a = &g;
        if (!std::strcmp(g.id, "B1_bri:red@2")) b = &g;
    }
    CHECK(a && b && a->len == b->len && std::memcmp(a->data, b->data, a->len) == 0);
}

static void test_encoder_limits() {
    const ProtocolProfile* p = find_protocol_profile("hue-digital-v1");
    RawPixel px[3];
    px[0] = {0x1234, 0xffff, 0, 1, 0x8000};
    uint8_t buf[64];
    CHECK(frame_size(*p, 3) == 36);
    CHECK(frame_size(*p, 0) == 6);
    CHECK(frame_size(*p, p->max_units + 1u) == 0);
    CHECK(encode_frame(*p, px, 3, buf, 35) == 0);  // buffer too small
    CHECK(encode_frame(*p, px, 3, buf, sizeof(buf)) == 36);
    CHECK(buf[0] == 0x12 && buf[1] == 0x34 && buf[2] == 0xff && buf[3] == 0xff && buf[8] == 0x80 && buf[9] == 0x00);
    CHECK(buf[30] == 0x03 && buf[35] == 0x08);  // tail preserved verbatim
    RawPixel back[3];
    CHECK(decode_frame(*p, buf, 36, back, 3) == 3 && back[0] == px[0]);
    buf[31] ^= 1;
    CHECK(decode_frame(*p, buf, 36, back, 3) == -1);       // tail mismatch detected
    CHECK(decode_frame(*p, buf, 36, back, 3, false) == 3);  // unless explicitly ignored
    CHECK(decode_frame(*p, buf, 35, back, 3) == -1);       // bad length
    CHECK(decode_frame(*p, buf, 36, back, 2) == -1);       // capacity
}

static void test_strip_raw_and_mock() {
    const StripProfile* s = find_strip_profile("hue-omniglow");
    CHECK(s != nullptr && s->protocol != nullptr);
    if (!s) return;
    MockTransport t;
    RawPixel px[24];
    uint8_t frame[24 * 10 + 6];
    HueStrip strip(*s, t, 24, px, frame, sizeof(frame));
    CHECK(strip.begin());
    CHECK(t.timing().slot_ns == 1250);
    strip.setBrightness(0.1f);  // must NOT affect raw
    strip.fillRaw({0xFED9, 0x00B1, 0, 0x01AD, 0});
    CHECK(strip.show());
    CHECK(t.frames().size() == 1 && t.frames()[0].size() == 246);
    // Must equal the captured red@254 frame byte-for-byte.
    for (const Golden& g : kGolden)
        if (!std::strcmp(g.id, "B1_bri:red@254"))
            CHECK(g.len == 246 && std::memcmp(t.frames()[0].data(), g.data, g.len) == 0);
    CHECK(!strip.setRaw(24, {}));
    // hue-omniglow currently has the raw colour profile: RGB requests are rejected, not guessed.
    CHECK(!strip.setRGB(0, 255, 0, 0));
}

static void test_generic_engine() {
    GenericRgbcctEngine e;
    RawPixel out;
    CHECK(e.map(ColorRequest::RGB8(255, 0, 0, 1.f), out) && out.red == 65535 && out.green == 0);
    CHECK(e.map(ColorRequest::RGB8(255, 0, 0, 0.f), out) && out.red == 0);
    CHECK(e.map(ColorRequest::Mired(500, 1.f), out) && out.warm_white == 65535 && out.cold_white == 0);
    CHECK(e.map(ColorRequest::Mired(153, 1.f), out) && out.cold_white == 65535 && out.warm_white == 0);
    CHECK(!e.map(ColorRequest::XY(0.3f, 0.3f, 1.f), out));
    CHECK(ColorRequest::Kelvin(4000, 1.f).mired == 250);
    RawColorEngine r;
    CHECK(!r.map(ColorRequest::RGB8(1, 2, 3), out));
}

static void test_registry() {
    CHECK(strip_profile_count() >= 2);
    CHECK(find_strip_profile("hue-flux") != nullptr);
    CHECK(find_strip_profile("nope") == nullptr);
    CHECK(find_color_profile("raw") != nullptr);
    for (size_t i = 0; i < strip_profile_count(); ++i) {
        const StripProfile* s = strip_profile_at(i);
        CHECK(s->protocol && s->color && s->color->engine);
    }
}

int main() {
    test_golden_roundtrip();
    test_golden_content();
    test_encoder_limits();
    test_strip_raw_and_mock();
    test_generic_engine();
    test_registry();
    std::printf("hue-digital-strip host tests: %d passed, %d failed (%zu golden frames)\n", g_pass, g_fail,
                sizeof(kGolden) / sizeof(kGolden[0]));
    return g_fail ? 1 : 0;
}
