// SPDX-License-Identifier: MIT
// hue-digital-strip — ESP32 RMT transport (ESP-IDF >= 5.1).
//
// STATUS: EXPERIMENTAL. Compiles for ESP32-C6 with ESP-IDF v5.5.6; NOT yet
// tested on a strip. Without DMA the RMT is refilled from an interrupt; upstream
// (fortun8te PROTOCOL_V2 §6) reports stretched bits under load with that
// approach. Use with_dma on targets that support it (ESP32-S3/P4) and validate
// timing with a capture before relying on it.
#pragma once

#ifdef ESP_PLATFORM

#include "driver/gpio.h"
#include "driver/rmt_encoder.h"
#include "driver/rmt_tx.h"
#include "soc/soc_caps.h"
#include "hue_strip/transport.h"

namespace hue_strip {

class Esp32RmtTransport final : public Transport {
public:
    struct Config {
        gpio_num_t gpio;
        uint32_t resolution_hz = 40000000;  // 25 ns ticks
        size_t mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL;  // chip minimum (48 on C6, 64 on ESP32/S3)
        bool with_dma = false;
        bool invert_out = false;            // e.g. inverting output buffer
    };

    explicit Esp32RmtTransport(const Config& cfg) : cfg_(cfg) {}
    ~Esp32RmtTransport() override;

    bool begin(const BitTiming& timing) override;
    bool send(const uint8_t* frame, size_t len) override;
    bool wait_idle(uint32_t timeout_ms) override;
    const char* name() const override { return "esp32-rmt"; }

private:
    Config cfg_;
    BitTiming timing_{};
    rmt_channel_handle_t chan_ = nullptr;
    rmt_encoder_handle_t enc_ = nullptr;
    int64_t busy_until_us_ = 0;  // end of last frame + reset gap
};

}  // namespace hue_strip

#endif  // ESP_PLATFORM
