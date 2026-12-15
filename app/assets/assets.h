/*
 * SPDX-FileCopyrightText: 2025 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "images.h"
#include <lvgl.h>

// Only the existing screens need these bindings until they move to Canvas.
inline lv_image_dsc_t screen_image(const mcui::render::SurfaceView& source)
{
    lv_image_dsc_t image{};
    image.header.magic  = LV_IMAGE_HEADER_MAGIC;
    image.header.cf     = source.format == mcui::render::PixelFormat::kRgb565 ? LV_COLOR_FORMAT_RGB565
                                                                              : LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED;
    image.header.w      = source.width;
    image.header.h      = source.height;
    image.header.stride = source.stride_bytes;
    image.data_size     = source.stride_bytes * source.height;
    image.data          = static_cast<const uint8_t*>(source.data);
    return image;
}

inline const auto internal_i2c_dev_chart = screen_image(assets::internal_i2c_dev_chart);
inline const auto mouse_cursor           = screen_image(assets::mouse_cursor);
inline const auto porta_i2c_dev_chart    = screen_image(assets::porta_i2c_dev_chart);
inline const auto porta_i2c_ext5v_on     = screen_image(assets::porta_i2c_ext5v_on);
inline const auto arrow_state_on         = screen_image(assets::arrow_state_on);
inline const auto chg_arrow_down         = screen_image(assets::chg_arrow_down);
inline const auto chg_arrow_up           = screen_image(assets::chg_arrow_up);
inline const auto launcher_bg            = screen_image(assets::launcher_bg);
inline const auto logo_suffix            = screen_image(assets::logo_suffix);
inline const auto logo_tab               = screen_image(assets::logo_tab);
inline const auto sw_chg_off             = screen_image(assets::sw_chg_off);
inline const auto sw_chg_on              = screen_image(assets::sw_chg_on);
inline const auto sw_off                 = screen_image(assets::sw_off);
inline const auto sw_on                  = screen_image(assets::sw_on);
inline const auto sw_qc_off              = screen_image(assets::sw_qc_off);
inline const auto sw_qc_on               = screen_image(assets::sw_qc_on);
inline const auto sw_rf_h                = screen_image(assets::sw_rf_h);
inline const auto sw_rf_l                = screen_image(assets::sw_rf_l);
#if TAB5_BOARD_TAB5X
inline const auto sw_s_off = screen_image(assets::sw_s_off);
inline const auto sw_s_on  = screen_image(assets::sw_s_on);
#endif
