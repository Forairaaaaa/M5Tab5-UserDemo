#include "dsi_display.h"
#include <bsp/display.h>
#include <esp_cache.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_private/esp_cache_private.h>

namespace tab5 {

namespace {
constexpr char _tag[]         = "display";
constexpr size_t _strip_bytes = stripPixels * sizeof(uint16_t);
constexpr size_t _frame_bytes = framePixels * sizeof(uint16_t);
constexpr uint32_t _dma_caps  = MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA;
static_assert(BSP_LCD_H_RES == nativeWidth && BSP_LCD_V_RES == nativeHeight && BSP_LCD_BITS_PER_PIXEL == 16);

bool IRAM_ATTR transfer_complete(ppa_client_handle_t, ppa_event_data_t*, void* data)
{
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(data), &wake);
    return wake == pdTRUE;
}
}  // namespace

esp_err_t DsiDisplay::open(esp_lcd_panel_handle_t panel)
{
    if (!panel) {
        return ESP_ERR_INVALID_ARG;
    }
    if (_raster) {
        return ESP_ERR_INVALID_STATE;
    }
    void* buffer      = nullptr;
    const auto result = esp_lcd_dpi_panel_get_frame_buffer(panel, 1, &buffer);
    if (result != ESP_OK) {
        return result;
    }
    if (!buffer) {
        return ESP_ERR_INVALID_STATE;
    }

    _frame  = static_cast<uint16_t*>(buffer);
    _raster = static_cast<uint16_t*>(heap_caps_malloc(_strip_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!_raster) {
        return ESP_ERR_NO_MEM;
    }
    const auto ppa = enable_ppa();
    if (ppa != ESP_OK) {
        ESP_LOGW(_tag, "PPA unavailable (%s), using CPU rotation", esp_err_to_name(ppa));
        release_ppa();
        configure(_frame);
    } else {
        configure(_frame, _staging[0], _staging[1]);
    }
    return ESP_OK;
}

render::Surface DsiDisplay::surface() const
{
    return render::Surface::FromBytes(_raster, screen.width, stripRows, screen.width * 2, render::PixelFormat::kRgb565);
}

esp_err_t DsiDisplay::enable_ppa()
{
    size_t alignment  = 0;
    const auto result = esp_cache_get_alignment(_dma_caps, &alignment);
    if (result != ESP_OK) {
        return result;
    }
    if (!alignment || reinterpret_cast<uintptr_t>(_frame) % alignment || _strip_bytes % alignment ||
        _frame_bytes % alignment) {
        return ESP_ERR_INVALID_SIZE;
    }

    for (size_t i = 0; i < _staging.size(); ++i) {
        _staging[i] = static_cast<uint16_t*>(heap_caps_aligned_alloc(alignment, _strip_bytes, _dma_caps));
        _done[i]    = xSemaphoreCreateBinary();
        if (!_staging[i] || !_done[i]) {
            return ESP_ERR_NO_MEM;
        }
    }
    ppa_client_config_t config{};
    config.oper_type             = PPA_OPERATION_SRM;
    config.max_pending_trans_num = _staging.size();
    config.data_burst_length     = PPA_DATA_BURST_LENGTH_64;
    const auto registered        = ppa_register_client(&config, &_client);
    if (registered != ESP_OK) {
        return registered;
    }
    ppa_event_callbacks_t callbacks{};
    callbacks.on_trans_done = transfer_complete;
    return ppa_client_register_event_callbacks(_client, &callbacks);
}

bool DsiDisplay::start(int slot, const uint16_t* pixels, render::Rect target)
{
    // IDF 5.5.5 SRM writes back the input and invalidates the aligned output rows.
    // The input is packed, so the rotated rectangle gives both original dimensions.
    ppa_srm_oper_config_t op{};
    op.in.buffer = pixels;
    op.in.pic_w = op.in.block_w = target.height;
    op.in.pic_h = op.in.block_h = target.width;
    op.in.srm_cm                = PPA_SRM_COLOR_MODE_RGB565;
    op.out.buffer               = _frame;
    op.out.buffer_size          = _frame_bytes;
    op.out.pic_w                = nativeWidth;
    op.out.pic_h                = nativeHeight;
    op.out.block_offset_x       = target.x;
    op.out.block_offset_y       = target.y;
    op.out.srm_cm               = PPA_SRM_COLOR_MODE_RGB565;
    op.rotation_angle           = PPA_SRM_ROTATION_ANGLE_90;
    op.scale_x = op.scale_y = 1.0f;
    op.alpha_update_mode    = PPA_ALPHA_NO_CHANGE;
    op.mode                 = PPA_TRANS_MODE_NON_BLOCKING;
    op.user_data            = _done[slot];
    const auto result       = ppa_do_scale_rotate_mirror(_client, &op);
    if (result == ESP_OK) {
        return true;
    }
    ESP_LOGW(_tag, "PPA rejected strip (%s), switching to CPU after drain", esp_err_to_name(result));
    return false;
}

bool DsiDisplay::wait(int slot)
{
    if (xSemaphoreTake(_done[slot], pdMS_TO_TICKS(500)) == pdTRUE) {
        return true;
    }
    ESP_LOGE(_tag, "PPA strip %d still in flight after 500 ms", slot);
    return false;
}

bool DsiDisplay::sync(int firstRow, int rows)
{
    const auto result = esp_cache_msync(_frame + firstRow * nativeWidth, rows * nativeWidth * sizeof(uint16_t),
                                        ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
    if (result != ESP_OK) {
        ESP_LOGE(_tag, "Scanout cache writeback failed (%s)", esp_err_to_name(result));
    }
    return result == ESP_OK;
}

void DsiDisplay::release_ppa()
{
    if (_client && ppa_unregister_client(_client) != ESP_OK) {
        ESP_LOGE(_tag, "PPA still active, retaining DMA buffers and callbacks");
        return;
    }
    _client = nullptr;
    for (size_t i = 0; i < _staging.size(); ++i) {
        if (_done[i]) {
            vSemaphoreDelete(_done[i]);
        }
        heap_caps_free(_staging[i]);
        _staging[i] = nullptr;
        _done[i]    = nullptr;
    }
}

DsiDisplay::~DsiDisplay()
{
    heap_caps_free(_raster);
    // The ISR holds only a semaphore handle, never a pointer to this object.
    if (drain()) {
        release_ppa();
    } else {
        ESP_LOGE(_tag, "Unconfirmed DMA completion, retaining PPA buffers and callbacks");
    }
}

}  // namespace tab5
