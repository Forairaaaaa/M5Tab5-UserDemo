/*
 * SPDX-FileCopyrightText: 2025 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal/hal_esp32.h"
#include <algorithm>
extern "C" {
#include "utils/rx8130/rx8130.h"
}
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_chip_info.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <bsp/m5stack_tab5.h>
#include <input/device.h>
#include <esp_lvgl_port.h>
#include <assets/assets.h>
#include <apps/utils/ui/lock.h>

static constexpr char _tag[] = "hal";

void HalEsp32::init()
{
    ESP_LOGI(_tag, "init");

    // The bootloader refuses images built for the other chip family, so a mismatch here means
    // the build-time variant logic is wrong, not the board.
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    const bool chip_is_v3 = chip_info.revision >= 300;
    ESP_LOGI(_tag, "chip revision v%d.%d, board variant: %s", chip_info.revision / 100, chip_info.revision % 100,
                   TAB5_BOARD_TAB5X ? "Tab5X" : "Tab5");
    if (chip_is_v3 != (TAB5_BOARD_TAB5X == 1)) {
        ESP_LOGW(_tag, "board variant does not match the chip revision");
    }

    ESP_LOGI(_tag, "camera init");
    bsp_cam_osc_init();

    ESP_LOGI(_tag, "i2c init");
    bsp_i2c_init();

    ESP_LOGI(_tag, "io expander init");
    i2c_master_bus_handle_t i2c_bus_handle = bsp_i2c_get_handle();
    bsp_io_expander_pi4ioe_init(i2c_bus_handle);

    setChargeQcEnable(true);
    delay(50);
    setChargeEnable(true);
    // setChargeEnable(false);

    ESP_LOGI(_tag, "i2c scan");
    bsp_i2c_scan();

    ESP_LOGI(_tag, "codec init");
    delay(200);
    bsp_codec_init();

    ESP_LOGI(_tag, "imu init");
    imu_init();

    ESP_LOGI(_tag, "ina226 init");
    ina226.begin(i2c_bus_handle, 0x41);
    ina226.configure(INA226_AVERAGES_16, INA226_BUS_CONV_TIME_1100US, INA226_SHUNT_CONV_TIME_1100US,
                     INA226_MODE_SHUNT_BUS_CONT);
    ina226.calibrate(0.005, 8.192);
    ESP_LOGI(_tag, "bus voltage: %.2f", static_cast<double>(ina226.readBusVoltage()));

    ESP_LOGI(_tag, "rx8130 init");
    rx8130.begin(i2c_bus_handle, 0x32);
    rx8130.initBat();
    clearRtcIrq();
    update_system_time();

    ESP_LOGI(_tag, "display init");
    bsp_reset_tp();
    const lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_ERROR_CHECK(lvgl_port_init(&port));
    bsp_lcd_handles_t lcd{};
    ESP_ERROR_CHECK(bsp_display_new_with_handles(nullptr, &lcd));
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

    ESP_ERROR_CHECK(tab5::input().open());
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
        data->state = lv_indev_get_state(device);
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

    ESP_LOGI(_tag, "usb host init");
    bsp_usb_host_start(BSP_USB_HOST_POWER_MODE_USB_DEV, true);

    ESP_LOGI(_tag, "hid init");
    hid_init();

    ESP_LOGI(_tag, "rs485 init");
    rs485_init();

    ESP_LOGI(_tag, "set gpio output capability");
    set_gpio_output_capability();
}

static const gpio_num_t _driver_gpios[] = {
    // EXT I2C
    GPIO_NUM_0,
    GPIO_NUM_1,
    // esp-hosted esp32c6
    GPIO_NUM_8,
    GPIO_NUM_9,
    GPIO_NUM_10,
    GPIO_NUM_11,
    GPIO_NUM_12,
    GPIO_NUM_13,
    GPIO_NUM_15,
    // Display
    GPIO_NUM_22,
    GPIO_NUM_23,
    // Audio
    GPIO_NUM_26,
    GPIO_NUM_27,
    GPIO_NUM_28,
    GPIO_NUM_29,
    GPIO_NUM_30,
    // SYS I2C
    GPIO_NUM_31,
    GPIO_NUM_32,
    // uSD card
    GPIO_NUM_39,
    GPIO_NUM_40,
    GPIO_NUM_41,
    GPIO_NUM_42,
    GPIO_NUM_43,
    GPIO_NUM_44,
};

void HalEsp32::set_gpio_output_capability()
{
    // gpio_set_drive_capability((gpio_num_t)48, GPIO_DRIVE_CAP_0);
    for (int i = 0; i < sizeof(_driver_gpios) / sizeof(_driver_gpios[0]); i++) {
        gpio_num_t gpio = _driver_gpios[i];
        esp_err_t ret   = gpio_set_drive_capability(gpio, GPIO_DRIVE_CAP_0);
        if (ret == ESP_OK) {
            printf("GPIO %d drive capability set to GPIO_DRIVE_CAP_0\n", gpio);
        } else {
            printf("Failed to set GPIO %d drive capability: %s\n", gpio, esp_err_to_name(ret));
        }
    }
}

/* -------------------------------------------------------------------------- */
/*                                   System                                   */
/* -------------------------------------------------------------------------- */
#include <driver/temperature_sensor.h>
static temperature_sensor_handle_t _temp_sensor = nullptr;

void HalEsp32::delay(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

uint32_t HalEsp32::millis()
{
    return esp_timer_get_time() / 1000;
}

int HalEsp32::getCpuTemp()
{
    if (_temp_sensor == nullptr) {
        temperature_sensor_config_t temp_sensor_config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(20, 100);
        temperature_sensor_install(&temp_sensor_config, &_temp_sensor);
        temperature_sensor_enable(_temp_sensor);
    }

    float temp = 0;
    temperature_sensor_get_celsius(_temp_sensor, &temp);

    return temp;
}

/* -------------------------------------------------------------------------- */
/*                                   Display                                  */
/* -------------------------------------------------------------------------- */
void HalEsp32::setDisplayBrightness(uint8_t brightness)
{
    _current_lcd_brightness = std::clamp((int)brightness, 0, 100);
    ESP_LOGI("hal", "set display brightness: %d%%", _current_lcd_brightness);
    bsp_display_brightness_set(_current_lcd_brightness);
}

uint8_t HalEsp32::getDisplayBrightness()
{
    return _current_lcd_brightness;
}

std::string HalEsp32::getDisplayPanelIc()
{
    return std::string(bsp_display_get_panel_ic());
}

LvglLockGuard::LvglLockGuard()
{
    lvgl_port_lock(0);
}

LvglLockGuard::~LvglLockGuard()
{
    lvgl_port_unlock();
}

/* -------------------------------------------------------------------------- */
/*                                     RTC                                    */
/* -------------------------------------------------------------------------- */
void HalEsp32::clearRtcIrq()
{
    ESP_LOGI(_tag, "clear rtc irq");
    rx8130.clearIrqFlags();
    rx8130.disableIrq();
}

void HalEsp32::getRtcTime(tm* time)
{
    rx8130.getTime(time);
}

void HalEsp32::setRtcTime(tm time)
{
    ESP_LOGI(_tag, "set rtc time to %d/%d/%d %02d:%02d:%02d", time.tm_year + 1900, time.tm_mon + 1,
                   time.tm_mday, time.tm_hour, time.tm_min, time.tm_sec);
    rx8130.setTime(&time);
    delay(50);

    update_system_time();
}

void HalEsp32::update_system_time()
{
    ESP_LOGI(_tag, "update system time");
    struct tm time;
    rx8130.getTime(&time);
    ESP_LOGI(_tag, "sync to rtc time: %d-%02d-%02d %02d:%02d:%02d", time.tm_year + 1900,
                   time.tm_mon + 1, time.tm_mday, time.tm_hour, time.tm_min, time.tm_sec);
    struct timeval now;
    now.tv_sec  = mktime(&time);
    now.tv_usec = 0;
    settimeofday(&now, NULL);
}

/* -------------------------------------------------------------------------- */
/*                                   SD Card                                  */
/* -------------------------------------------------------------------------- */
#include <dirent.h>
#include <sys/types.h>

bool HalEsp32::isSdCardMounted()
{
    return true;
}

std::vector<hal::HalBase::FileEntry_t> HalEsp32::scanSdCard(const std::string& dirPath)
{
    std::vector<hal::HalBase::FileEntry_t> file_entries;

    ESP_LOGI(_tag, "init sd card");
    if (bsp_sdcard_init("/sd", 25) != ESP_OK) {
        ESP_LOGE(_tag, "failed to mount sd card");
        return file_entries;
    }

    std::string target_path = "/sd/" + dirPath;

    DIR* dir = opendir(target_path.c_str());
    if (dir == nullptr) {
        ESP_LOGE(_tag, "failed to open directory: %s", target_path.c_str());
        return file_entries;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (std::string(entry->d_name) == "." || std::string(entry->d_name) == "..") {
            continue;
        }

        hal::HalBase::FileEntry_t file_entry;
        file_entry.name  = entry->d_name;
        file_entry.isDir = (entry->d_type == DT_DIR);
        file_entries.push_back(file_entry);
    }

    closedir(dir);

    ESP_LOGI(_tag, "deinit sd card");
    bsp_sdcard_deinit("/sd");

    return file_entries;
}

/* -------------------------------------------------------------------------- */
/*                                  Interface                                 */
/* -------------------------------------------------------------------------- */
bool HalEsp32::usbCDetect()
{
    return bsp_usb_c_detect();
    // return false;
}

bool HalEsp32::headPhoneDetect()
{
    return bsp_headphone_detect();
}

std::vector<uint8_t> HalEsp32::i2cScan(bool isInternal)
{
    i2c_master_bus_handle_t i2c_bus_handle;
    std::vector<uint8_t> addrs;

    if (isInternal) {
        i2c_bus_handle = bsp_i2c_get_handle();
    } else {
        i2c_bus_handle = bsp_ext_i2c_get_handle();
    }

    esp_err_t ret;
    uint8_t address;

    for (int i = 16; i < 128; i += 16) {
        for (int j = 0; j < 16; j++) {
            fflush(stdout);
            address = i + j;
            ret     = i2c_master_probe(i2c_bus_handle, address, 50);
            if (ret == ESP_OK) {
                addrs.push_back(address);
            }
        }
    }

    return addrs;
}

void HalEsp32::initPortAI2c()
{
    ESP_LOGI(_tag, "init port a i2c");
    bsp_ext_i2c_init();
}

void HalEsp32::deinitPortAI2c()
{
    ESP_LOGI(_tag, "deinit port a i2c");
    bsp_ext_i2c_deinit();
}

void HalEsp32::gpioInitOutput(uint8_t pin)
{
    gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLUP_ONLY);
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT);
}

void HalEsp32::gpioSetLevel(uint8_t pin, bool level)
{
    gpio_set_level((gpio_num_t)pin, level);
}

void HalEsp32::gpioReset(uint8_t pin)
{
    gpio_set_level((gpio_num_t)pin, false);
}
