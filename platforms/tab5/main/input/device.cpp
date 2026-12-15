#include "device.h"
#include <bsp/m5stack_tab5.h>
#include <bsp/touch.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <cstring>

namespace tab5 {
namespace {
uint32_t nowMs()
{
    return esp_timer_get_time() / 1000;
}

void IRAM_ATTR touchReady(esp_lcd_touch_handle_t handle)
{
    static_assert(std::atomic_bool::is_always_lock_free);
    static_cast<std::atomic_bool*>(handle->config.user_data)->store(true, std::memory_order_relaxed);
}
}  // namespace

DeviceInput& input()
{
    static DeviceInput instance;
    return instance;
}

esp_err_t DeviceInput::open()
{
    if (touch_) return ESP_ERR_INVALID_STATE;
    const auto result = bsp_touch_new(nullptr, &touch_);
    if (result != ESP_OK) return result;
    interrupt_ = std::strcmp(bsp_display_get_panel_ic(), "ILI9881C") != 0;
    if (interrupt_) {
        return esp_lcd_touch_register_interrupt_callback_with_data(touch_, touchReady, &notified_);
    }
    return ESP_OK;
}

void DeviceInput::sample(uint32_t now, bool force)
{
    if (!touch_) return;
    if (interrupt_) {
        if (!notified_.exchange(false, std::memory_order_relaxed) && !force) return;
    } else if (!force && now - sampled_ < 20) {
        return;
    }
    sampled_ = now;
    esp_lcd_touch_point_data_t point{};
    uint8_t count = 0;
    if (esp_lcd_touch_read_data(touch_) != ESP_OK || esp_lcd_touch_get_data(touch_, &point, &count, 1) != ESP_OK) {
        pointer.touchError(now);
        return;
    }
    pointer.touch(now, count != 0, point.x, point.y);
}

bool DeviceInput::poll(hal::Input& event)
{
    if (pointer.poll(event)) return true;
    sample(nowMs());
    return pointer.poll(event);
}

void DeviceInput::waitForWake()
{
    pointer.suspend(nowMs());
    // The release that opened the dialog may have been the last ST712x interrupt.
    sample(nowMs(), true);
    while (!pointer.wakeReady()) {
        vTaskDelay(pdMS_TO_TICKS(20));
        sample(nowMs(), true);
    }
    pointer.resume(nowMs());
}
}  // namespace tab5
