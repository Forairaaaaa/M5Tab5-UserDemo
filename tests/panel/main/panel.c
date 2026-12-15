#include "bsp/m5stack_tab5.h"
#include "bsp/touch.h"
#include "esp_log.h"

#ifdef TEST_SCANOUT
esp_err_t test_scanout(esp_lcd_panel_handle_t panel);
#endif

void app_main(void)
{
    ESP_ERROR_CHECK(bsp_i2c_init());
    bsp_io_expander_pi4ioe_init(bsp_i2c_get_handle());
    bsp_reset_tp();

    bsp_lcd_handles_t lcd;
    ESP_ERROR_CHECK(bsp_display_new_with_handles(NULL, &lcd));
    esp_lcd_touch_handle_t touch;
    ESP_ERROR_CHECK(bsp_touch_new(NULL, &touch));

    void* scanout = NULL;
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_get_frame_buffer(lcd.panel, 1, &scanout));
    ESP_LOGI("panel", "%s %dx%d framebuffer %p", bsp_display_get_panel_ic(), BSP_LCD_H_RES, BSP_LCD_V_RES, scanout);
    ESP_ERROR_CHECK(esp_lcd_touch_read_data(touch));
#ifdef TEST_SCANOUT
    ESP_ERROR_CHECK(test_scanout(lcd.panel));
#endif
    ESP_ERROR_CHECK(bsp_display_brightness_set(60));
}
