// SPDX-License-Identifier: MIT
// hue-digital-strip — transport abstraction (physical transmission of frames).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "hue_strip/protocol.h"

namespace hue_strip {

class Transport {
public:
    virtual ~Transport() = default;
    // Prepare the peripheral for the given line timing. Returns false on error.
    virtual bool begin(const BitTiming& timing) = 0;
    // Queue one complete frame. The transport guarantees the reset gap
    // (timing.reset_us) before the next frame starts. Returns false on error.
    virtual bool send(const uint8_t* frame, size_t len) = 0;
    // Block until the last frame and its reset gap are complete.
    virtual bool wait_idle(uint32_t timeout_ms) = 0;
    virtual const char* name() const = 0;
};

// Records frames in memory. For unit tests and host tools; never touches hardware.
class MockTransport final : public Transport {
public:
    bool begin(const BitTiming& timing) override { timing_ = timing; begun_ = true; return true; }
    bool send(const uint8_t* frame, size_t len) override {
        if (!begun_) return false;
        frames_.emplace_back(frame, frame + len);
        return true;
    }
    bool wait_idle(uint32_t) override { return true; }
    const char* name() const override { return "mock"; }

    const std::vector<std::vector<uint8_t>>& frames() const { return frames_; }
    const BitTiming& timing() const { return timing_; }
    void clear() { frames_.clear(); }

private:
    BitTiming timing_{};
    bool begun_ = false;
    std::vector<std::vector<uint8_t>> frames_;
};

// Portable helper: duration in ticks of `ns` at `resolution_hz`, rounded.
inline uint32_t ns_to_ticks(uint32_t ns, uint32_t resolution_hz) {
    return static_cast<uint32_t>((static_cast<uint64_t>(ns) * resolution_hz + 500000000ull) / 1000000000ull);
}

}  // namespace hue_strip
