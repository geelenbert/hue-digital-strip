// SPDX-License-Identifier: MIT
// Host unit tests (no external test framework).
#include <cstdio>
#include <cstring>
#include <vector>

#include "hue_strip/strip.h"
#include "hue_strip/table_engine.h"
#include "hue_strip/dimgrid_engine.h"
#include <cmath>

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
    // hue-omniglow uses the measured calibration table: RGB requests are mapped.
    CHECK(strip.setRGB(0, 255, 0, 0));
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

struct TableVector { const char* id; int kind; int mode; float a, b, bri; float expected[5]; };
#include "fixtures/table_vectors.inc"
static const TableVector kTableVectors[] = { TABLE_VECTORS };

// The C++ table engine reproduces the Python reference (float32 vs float64: <= 2 counts).
static void test_table_engine_vectors() {
    int checked = 0;
    float worst = 0.f;
    for (const TableVector& t : kTableVectors) {
        const ColorProfile* cp = find_color_profile(t.id);
        CHECK(cp != nullptr);
        if (!cp) continue;
        float v[5];
        if (t.kind == 1) {
            const auto* e = static_cast<const HueDimGridEngine*>(cp->engine);
            if (t.mode == 0) e->mapXY(t.a, t.b, t.bri, v); else e->mapMired(t.a, t.bri, v);
        } else {
            const auto* e = static_cast<const HueTableEngine*>(cp->engine);
            if (t.mode == 0) e->mapXY(t.a, t.b, t.bri, v); else e->mapMired(t.a, t.bri, v);
        }
        for (int c = 0; c < 5; ++c) {
            float d = std::fabs(v[c] - t.expected[c]);
            if (d > worst) worst = d;
            if (d > 2.f) std::fprintf(stderr, "  vector %d mode %d (%g,%g)@%g ch%d: %g vs %g\n", checked, t.mode, t.a, t.b, t.bri, c, v[c], t.expected[c]);
            CHECK(d <= 2.f);
        }
        ++checked;
    }
    std::printf("table vectors: %d checked, worst deviation %.3f counts\n", checked, worst);
}

// Measured Hue values (hue-strip-research): red @254 -> FED9 00B1 0000 01AD 0000; off -> zeros; RGB path.
static void test_table_engine_requests() {
    const StripProfile* sp = find_strip_profile("hue-omniglow");
    CHECK(sp != nullptr && std::strcmp(sp->color->id, "hue-omniglow-table") == 0);
    if (!sp) return;
    const ColorEngine* e = sp->color->engine;
    RawPixel p;
    CHECK(e->map(ColorRequest::XY(0.6915f, 0.3083f, 1.f), p));
    // Gamut corner: bilinear on the 0.005 grid, within 1 % of full scale of the measured frame.
    CHECK(std::abs(static_cast<int>(p.red) - 0xFED9) <= 655 && std::abs(static_cast<int>(p.green) - 0x00B1) <= 655 &&
          p.blue == 0 && std::abs(static_cast<int>(p.warm_white) - 0x01AD) <= 655 && p.cold_white == 0);
    CHECK(e->map(ColorRequest::XY(0.3f, 0.3f, 0.f), p));
    CHECK(p.red == 0 && p.green == 0 && p.blue == 0 && p.warm_white == 0 && p.cold_white == 0);
    float x, y;
    HueTableEngine::rgbToXY(1.f, 0.f, 0.f, x, y);
    CHECK(std::fabs(x - 0.7006f) < 0.001f && std::fabs(y - 0.2993f) < 0.001f);
    CHECK(e->map(ColorRequest::RGB8(255, 0, 0, 1.f), p));
    CHECK(p.red > 60000 && p.blue < 1000);
    CHECK(e->map(ColorRequest::Mired(370, 1.f), p));
    CHECK(p.warm_white > 40000);
}

// Gradient scenes: at 24 units and full brightness the render reproduces the captured frame.
static void test_gradients() {
    for (const char* id : {"hue-omniglow-table", "hue-flux-table", "hue-gradient-table"}) {
        const ColorProfile* cp = find_color_profile(id);
        CHECK(cp && cp->gradients && cp->gradients->count == 75);
        if (!cp || !cp->gradients) continue;
        const GradientScene* sc = find_gradient_scene(*cp, "blossom");
        CHECK(sc != nullptr);
        if (!sc) continue;
        const ColorEngine* e = cp->engine;
        const int u = cp->gradients->units;
        std::vector<RawPixel> out(u);
        CHECK(e->renderGradient(*cp->gradients, *sc, 1.f, out.data(), u));
        // unit 0 = nearest the controller = last sample; unit u-1 = first sample
        for (int c = 0; c < 5; ++c) {
            CHECK(out[u - 1].channel(c) == sc->frame[c]);
            CHECK(out[0].channel(c) == sc->frame[(u - 1) * 5 + c]);
        }
        RawPixel nine[9];
        e->renderGradient(*cp->gradients, *sc, 1.f, nine, 9);
        for (int c = 0; c < 5; ++c) CHECK(nine[8].channel(c) == sc->frame[c] && nine[0].channel(c) == sc->frame[(u - 1) * 5 + c]);
        e->renderGradient(*cp->gradients, *sc, 0.f, nine, 9);
        CHECK(nine[4].red == 0 && nine[4].cold_white == 0);
    }
    CHECK(find_gradient_scene(*find_color_profile("hue-omniglow-table"), "no-such-scene") == nullptr);
}

// Hue gradient lightstrip (LCX004): 16 units + 1-byte tail 00; measured frames (G0/G1, 2026-12-11).
static void test_gradient_strip() {
    const StripProfile* sp = find_strip_profile("hue-gradient");
    CHECK(sp != nullptr);
    if (!sp) return;
    CHECK(sp->protocol->tail_len == 1 && sp->protocol->tail[0] == 0x00);
    CHECK(frame_size(*sp->protocol, 16) == 161);
    // captured red frame (x 0.68, y 0.31 @254): ffff 0000 0000 0051 0366 x16 + 00
    uint8_t cap[161];
    const uint8_t unit[10] = {0xff, 0xff, 0, 0, 0, 0, 0x00, 0x51, 0x03, 0x66};
    for (int i = 0; i < 16; ++i) std::memcpy(cap + i * 10, unit, 10);
    cap[160] = 0;
    RawPixel px[16];
    CHECK(decode_frame(*sp->protocol, cap, 161, px, 16) == 16);
    uint8_t enc[200];
    CHECK(encode_frame(*sp->protocol, px, 16, enc, sizeof(enc)) == 161 && std::memcmp(enc, cap, 161) == 0);
    // engine: the clamped red corner at 254 is the measured frozen frame (65535, 0, 0, 23, 234)
    const auto* e = static_cast<const HueDimGridEngine*>(sp->color->engine);
    float v[5];
    e->mapXY(0.6915f, 0.3083f, 254.f, v);
    const float meas[5] = {65535.f, 0.f, 0.f, 23.f, 234.f};
    for (int c = 0; c < 5; ++c) CHECK(std::fabs(v[c] - meas[c]) < 330.f);  // 0.5 % of full scale
    // dimming is monotonic and reaches zero
    RawPixel a, b;
    CHECK(sp->color->engine->map(ColorRequest::XY(0.45f, 0.41f, 0.3f), a));
    CHECK(sp->color->engine->map(ColorRequest::XY(0.45f, 0.41f, 0.6f), b));
    CHECK(b.red >= a.red && b.green >= a.green && b.warm_white >= a.warm_white);
    CHECK(sp->color->engine->map(ColorRequest::XY(0.45f, 0.41f, 0.f), a) && a.red == 0);
    CHECK(sp->color->engine->map(ColorRequest::Mired(370, 1.f), a) && a.cold_white > 40000);  // wire position 5 = warm white on this strip
    // Scenes carry points (non-proportional scene dimming): full brightness reproduces the
    // measured frame, lower brightness is darker and monotonic.
    const ColorProfile* cp = sp->color;
    const GradientScene* sc = find_gradient_scene(*cp, "savanna_sunset");
    CHECK(sc != nullptr && sc->points != nullptr);
    if (!sc) return;
    RawPixel full[16], half[16], low[16];
    CHECK(cp->engine->renderGradient(*cp->gradients, *sc, 1.f, full, 16));
    cp->engine->renderGradient(*cp->gradients, *sc, 0.5f, half, 16);
    cp->engine->renderGradient(*cp->gradients, *sc, 0.1f, low, 16);
    for (int u = 0; u < 16; ++u) {
        for (int c = 0; c < 5; ++c) CHECK(std::abs(static_cast<int>(full[u].channel(c)) - sc->frame[(15 - u) * 5 + c]) <= 700);
        uint32_t sf = 0, sh = 0, sl = 0;
        for (int c = 0; c < 5; ++c) { sf += full[u].channel(c); sh += half[u].channel(c); sl += low[u].channel(c); }
        CHECK(sf >= sh && sh >= sl && sl > 0);
    }
}

int main() {
    test_gradients();
    test_gradient_strip();
    test_table_engine_vectors();
    test_table_engine_requests();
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
