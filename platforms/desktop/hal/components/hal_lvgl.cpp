/*
 * SPDX-FileCopyrightText: 2025 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "../hal_config.h"
#include "hal/hal.h"
#include <diagnostics.h>
#include <lvgl.h>
#include <mutex>
#include <thread>
#include <apps/utils/ui/lock.h>
// https://github.com/lvgl/lv_port_pc_vscode/blob/master/main/src/main.c

static constexpr char _tag[] = "lvgl";
static std::recursive_mutex _lvgl_mutex;

void init_desktop_widgets()
{
    APP_LOGI(_tag, "lvgl init");

    lv_init();

    lv_group_set_default(lv_group_create());

    auto display = lv_sdl_window_create(HAL_SCREEN_WIDTH, HAL_SCREEN_HEIGHT);
    lv_display_set_default(display);

    auto* lvTouchpad = lv_sdl_mouse_create();
    lv_indev_set_group(lvTouchpad, lv_group_get_default());
    lv_indev_set_display(lvTouchpad, display);

    auto mouse_wheel = lv_sdl_mousewheel_create();
    lv_indev_set_display(mouse_wheel, display);
    lv_indev_set_group(mouse_wheel, lv_group_get_default());

    auto keyboard = lv_sdl_keyboard_create();
    lv_indev_set_display(keyboard, display);
    lv_indev_set_group(keyboard, lv_group_get_default());

#if not defined(__APPLE__) && not defined(__MACH__)
    std::thread([]() {
        while (!hal::Check()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        while (true) {
            uint32_t time_till_next;
            {
                LvglLockGuard lock;
                time_till_next = lv_timer_handler();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(time_till_next));
        }
    }).detach();
#endif
}

LvglLockGuard::LvglLockGuard()
{
    _lvgl_mutex.lock();
}

LvglLockGuard::~LvglLockGuard()
{
    _lvgl_mutex.unlock();
}
