// SPDX-License-Identifier: MIT
// ESP-IDF example: drive a 24-unit OmniGlow strip with raw values (EXPERIMENTAL, untested on hardware).
// Never connect this output in parallel with an original Hue controller.
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hue_strip/esp32_rmt_transport.h"
#include "hue_strip/strip.h"

using namespace hue_strip;

extern "C" void app_main(void) {
    static Esp32RmtTransport::Config cfg{GPIO_NUM_2};
    static Esp32RmtTransport transport(cfg);
    static RawPixel pixels[24];
    static uint8_t frame[24 * 10 + 6];
    const StripProfile* profile = find_strip_profile("hue-omniglow");
    static HueStrip strip(*profile, transport, 24, pixels, frame, sizeof(frame));
    if (!strip.begin()) return;
    for (;;) {
        strip.fillRaw({0xFED9, 0x00B1, 0, 0x01AD, 0});  // captured "red" unit
        strip.show();
        vTaskDelay(pdMS_TO_TICKS(20));  // ~50 frames/s like the original controller
    }
}
