#include <assets/images.h>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <algorithm>
#include <cstdio>
#include <vector>

using namespace mcui::render;
using namespace assets;

static bool check(SurfaceView src, int width, int height, bool alpha = false)
{
    if (!src.Valid() || src.width != width || src.height != height ||
        src.format != (alpha ? PixelFormat::kArgb8888 : PixelFormat::kRgb565) ||
        src.stride_bytes != width * (alpha ? 4 : 2)) {
        return false;
    }
    std::vector<uint16_t> pixels(width * height);
    Surface dst = Surface::FromBytes(pixels.data(), width, height, width * 2, PixelFormat::kRgb565);
    DrawCmd cmd{};
    DisplayList list(&cmd, 1);
    Canvas canvas(list, {0, 0, src.width, src.height});
    SoftwareRasterizer raster;
    if (!canvas.BlitSurface(1, src, {}) ||
        RenderToSurface(raster, dst, list, Color::FromHex(0xffffff)) != RenderStatus::kOk) {
        return false;
    }
    if (!alpha) {
        return std::equal(pixels.begin(), pixels.end(), static_cast<const uint16_t*>(src.data));
    }
    bool opaque      = false;
    bool transparent = false;
    for (size_t i = 0; i < pixels.size(); ++i) {
        uint32_t color = static_cast<const uint32_t*>(src.data)[i];
        uint8_t a      = color >> 24;
        if ((color & 255) > a || ((color >> 8) & 255) > a || ((color >> 16) & 255) > a) {
            return false;
        }
        if (a == 0) {
            transparent = true;
            if (pixels[i] != 0xffff) return false;
        } else if (a == 255) {
            opaque = true;
            if (pixels[i] != Color::FromPremulArgb8888(color).ToRgb565()) return false;
        }
    }
    return transparent && opaque;
}

int main()
{
#define CHECK_IMAGE(name, ...)                      \
    if (!check(name, __VA_ARGS__)) {                \
        std::fprintf(stderr, "%s failed\n", #name); \
        return 1;                                   \
    }
    CHECK_IMAGE(launcher_bg, 1280, 720);
    CHECK_IMAGE(logo_tab, 180, 80);
    CHECK_IMAGE(logo_suffix, TAB5_BOARD_TAB5X ? 110 : 60, 80, true);
    CHECK_IMAGE(mouse_cursor, 60, 60, true);
    CHECK_IMAGE(internal_i2c_dev_chart, 500, 334);
    CHECK_IMAGE(porta_i2c_dev_chart, 500, 334);
    CHECK_IMAGE(porta_i2c_ext5v_on, 62, 55);
    CHECK_IMAGE(arrow_state_on, 18, 26);
    CHECK_IMAGE(chg_arrow_up, 20, 20);
    CHECK_IMAGE(chg_arrow_down, 20, 20);
    CHECK_IMAGE(sw_chg_on, 75, 42);
    CHECK_IMAGE(sw_chg_off, 75, 42);
    CHECK_IMAGE(sw_on, 75, 42);
    CHECK_IMAGE(sw_off, 75, 42);
    CHECK_IMAGE(sw_qc_on, 75, 42);
    CHECK_IMAGE(sw_qc_off, 75, 42);
    CHECK_IMAGE(sw_rf_h, 75, 42);
    CHECK_IMAGE(sw_rf_l, 75, 42);
#if TAB5_BOARD_TAB5X
    CHECK_IMAGE(sw_s_on, 54, 31);
    CHECK_IMAGE(sw_s_off, 54, 31);
#endif
    // The launcher and its opaque overlays expose the same background at the lower right.
    for (const auto& image : {launcher_bg, arrow_state_on, chg_arrow_down, chg_arrow_up, sw_chg_off, sw_chg_on, sw_off,
                              sw_on, sw_qc_off, sw_qc_on, sw_rf_h, sw_rf_l}) {
        const auto* pixels = static_cast<const uint16_t*>(image.data);
        if (pixels[image.width * image.height - 1] != Color::FromHex(0xe7e7e7).ToRgb565()) {
            std::fprintf(stderr, "Unexpected launcher background in %dx%d layer\n", image.width, image.height);
            return 1;
        }
    }
}
