// SPDX-License-Identifier: MIT
#ifdef ESP_PLATFORM

#include "hue_strip/esp32_rmt_transport.h"

#include "esp_rom_sys.h"
#include "esp_timer.h"

namespace hue_strip {

Esp32RmtTransport::~Esp32RmtTransport() {
    if (chan_) {
        rmt_disable(chan_);
        rmt_del_channel(chan_);
    }
    if (enc_) rmt_del_encoder(enc_);
}

bool Esp32RmtTransport::begin(const BitTiming& timing) {
    timing_ = timing;
    rmt_tx_channel_config_t tx = {};
    tx.gpio_num = cfg_.gpio;
    tx.clk_src = RMT_CLK_SRC_DEFAULT;
    tx.resolution_hz = cfg_.resolution_hz;
    tx.mem_block_symbols = cfg_.mem_block_symbols;
    tx.trans_queue_depth = 2;
    tx.flags.with_dma = cfg_.with_dma;
    tx.flags.invert_out = cfg_.invert_out;
    if (rmt_new_tx_channel(&tx, &chan_) != ESP_OK) return false;

    const uint32_t slot = ns_to_ticks(timing.slot_ns, cfg_.resolution_hz);
    const uint32_t h0 = ns_to_ticks(timing.t0h_ns, cfg_.resolution_hz);
    const uint32_t h1 = ns_to_ticks(timing.t1h_ns, cfg_.resolution_hz);
    if (!(h0 > 0 && h0 < h1 && h1 < slot)) return false;
    rmt_bytes_encoder_config_t bc = {};
    bc.bit0.level0 = 1;
    bc.bit0.duration0 = h0;
    bc.bit0.level1 = 0;
    bc.bit0.duration1 = slot - h0;
    bc.bit1.level0 = 1;
    bc.bit1.duration0 = h1;
    bc.bit1.level1 = 0;
    bc.bit1.duration1 = slot - h1;
    bc.flags.msb_first = 1;
    if (rmt_new_bytes_encoder(&bc, &enc_) != ESP_OK) return false;
    return rmt_enable(chan_) == ESP_OK;
}

bool Esp32RmtTransport::send(const uint8_t* frame, size_t len) {
    if (!chan_ || !enc_) return false;
    // Previous frame must be complete and the reset gap must have elapsed.
    if (rmt_tx_wait_all_done(chan_, 1000) != ESP_OK) return false;
    const int64_t now = esp_timer_get_time();
    if (now < busy_until_us_) esp_rom_delay_us(static_cast<uint32_t>(busy_until_us_ - now));
    rmt_transmit_config_t tc = {};
    tc.loop_count = 0;
    tc.flags.eot_level = 0;  // idle low
    if (rmt_transmit(chan_, enc_, frame, len, &tc) != ESP_OK) return false;
    const int64_t frame_us = static_cast<int64_t>(len) * 8 * timing_.slot_ns / 1000;
    busy_until_us_ = esp_timer_get_time() + frame_us + timing_.reset_us;
    return true;
}

bool Esp32RmtTransport::wait_idle(uint32_t timeout_ms) {
    if (!chan_) return false;
    if (rmt_tx_wait_all_done(chan_, static_cast<int>(timeout_ms)) != ESP_OK) return false;
    const int64_t now = esp_timer_get_time();
    if (now < busy_until_us_) esp_rom_delay_us(static_cast<uint32_t>(busy_until_us_ - now));
    return true;
}

}  // namespace hue_strip

#endif  // ESP_PLATFORM
