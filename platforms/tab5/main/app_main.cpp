/*
 * SPDX-FileCopyrightText: 2025 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "hal/hal_esp32.h"
#include <app.h>
#include <hal/hal.h>
#include <memory>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <input/device.h>
#include <esp_lvgl_port.h>
#include <assets/assets.h>
#include <apps/utils/ui/lock.h>

LvglLockGuard::LvglLockGuard()
{
    lvgl_port_lock(0);
}

LvglLockGuard::~LvglLockGuard()
{
    lvgl_port_unlock();
}

static void start_widgets(const bsp_lcd_handles_t& lcd)
{
    const lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_ERROR_CHECK(lvgl_port_init(&port));
    lvgl_port_display_cfg_t cfg{};
    cfg.io_handle         = lcd.io;
    cfg.panel_handle      = lcd.panel;
    cfg.control_handle    = lcd.control;
    cfg.buffer_size       = BSP_LCD_H_RES * BSP_LCD_V_RES;
    cfg.double_buffer     = true;
    cfg.hres              = BSP_LCD_H_RES;
    cfg.vres              = BSP_LCD_V_RES;
    cfg.color_format      = LV_COLOR_FORMAT_RGB565;
    cfg.flags.buff_dma    = true;
    cfg.flags.buff_spiram = true;
    cfg.flags.sw_rotate   = true;
    const lvgl_port_display_dsi_cfg_t dsi{};
    auto* lvDisp = lvgl_port_add_disp_dsi(&cfg, &dsi);
    ESP_ERROR_CHECK(lvDisp ? ESP_OK : ESP_FAIL);

    LvglLockGuard lock;
    lv_display_set_rotation(lvDisp, LV_DISPLAY_ROTATION_90);

    // Only the remaining widget views need native coordinates. The device and
    // MooncakeUI both exchange landscape events.
    auto* cursor = lv_image_create(lv_layer_top());
    lv_image_set_src(cursor, &mouse_cursor);
    lv_obj_add_flag(cursor, LV_OBJ_FLAG_HIDDEN);
    auto* input = lv_indev_create();
    ESP_ERROR_CHECK(input ? ESP_OK : ESP_ERR_NO_MEM);
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_driver_data(input, cursor);
    lv_indev_set_display(input, lvDisp);
    lv_timer_set_period(lv_indev_get_read_timer(input), 10);
    lv_indev_set_read_cb(input, [](lv_indev_t* device, lv_indev_data_t* data) {
        auto* cursor = static_cast<lv_obj_t*>(lv_indev_get_driver_data(device));
        data->state  = lv_indev_get_state(device);
        hal::Input event{};
        while (tab5::input().poll(event)) {
            if (event.kind == hal::Input::Cursor) {
                lv_obj_set_pos(cursor, event.x, event.y);
                lv_obj_remove_flag(cursor, LV_OBJ_FLAG_HIDDEN);
            } else if (event.kind == hal::Input::HideCursor) {
                lv_obj_add_flag(cursor, LV_OBJ_FLAG_HIDDEN);
            } else {
                if (event.kind == hal::Input::Cancel) {
                    lv_indev_reset(device, nullptr);
                    data->state = LV_INDEV_STATE_RELEASED;
                } else {
                    data->state = event.kind == hal::Input::Up ? LV_INDEV_STATE_RELEASED : LV_INDEV_STATE_PRESSED;
                    data->point = {event.y, 1279 - event.x};
                }
                data->continue_reading = true;
                break;
            }
        }
    });
    ESP_ERROR_CHECK(bsp_display_backlight_on());
}

extern "C" void app_main(void)
{
    // 应用层初始化回调
    app::InitCallback_t callback;

    callback.onHalInjection = []() {
        // 注入 ESP32 平台的硬件抽象
        auto board     = std::make_unique<HalEsp32>();
        auto* hardware = board.get();
        hal::Inject(std::move(board));
        start_widgets(hardware->lcd());
    };

    // 应用层启动
    app::Init(callback);
    while (!app::IsDone()) {
        app::Update();
        vTaskDelay(1);
    }
    app::Destroy();
}
