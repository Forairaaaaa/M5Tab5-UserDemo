#include <display/dsi_display.h>
#include "pattern.h"
#include <memory>
#include <new>

extern "C" esp_err_t test_scanout(esp_lcd_panel_handle_t panel)
{
    tab5::DsiDisplay display;
    const auto result = display.open(panel);
    if (result != ESP_OK) return result;
    std::unique_ptr<tab5::Renderer> renderer(new (std::nothrow) tab5::Renderer(display, display.surface()));
    if (!renderer) return ESP_ERR_NO_MEM;

    return drawPattern(*renderer) ? ESP_OK : ESP_FAIL;
}
