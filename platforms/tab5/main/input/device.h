#pragma once

#include "pointer.h"
#include <esp_lcd_touch.h>
#include <atomic>

namespace tab5 {

// Touch reads and wake handling run on the UI task. Other tasks only enqueue HID reports.
class DeviceInput final : public hal::InputSource {
public:
    esp_err_t open();
    bool poll(hal::Input& event) override;
    void waitForWake();
    PointerInput pointer;

private:
    void sample(uint32_t now, bool force = false);
    esp_lcd_touch_handle_t touch_ = nullptr;
    bool interrupt_               = false;
    std::atomic_bool notified_{false};
    uint32_t sampled_ = 0;
};

// The USB host and touch interrupt live for the lifetime of the firmware.
DeviceInput& input();
}  // namespace tab5
