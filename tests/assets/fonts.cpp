#include <assets/file_icons.h>
#include <ui/widgets/theme.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/frame_arena.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <algorithm>
#include <array>
#include <string>
#include <cstdio>

using namespace mcui::render;
namespace theme = ui::theme;

int main(int argc, char** argv)
{
    static_assert(&theme::body == &Montserrat22);
    constexpr std::array fonts{&Montserrat16, &Montserrat18, &Montserrat22,
                               &Montserrat24, &Montserrat28, &Montserrat36};
    constexpr std::array heights{18, 21, 24, 27, 30, 40};
    constexpr int width = 960, height = 432;
    std::array<uint16_t, width * height> pixels{};
    Surface surface = Surface::FromBytes(pixels.data(), width, height, width * 2, PixelFormat::kRgb565);
    std::array<DrawCmd, 24> commands;
    std::array<char, 8192> scratch;
    FrameArena arena(scratch.data(), scratch.size());
    DisplayList list(commands.data(), commands.size());
    Canvas canvas(list, {0, 0, width, height}, &arena);
    for (size_t i = 0; i < fonts.size(); ++i) {
        auto& font = *fonts[i];
        if (font.line_height != heights[i] || font.glyph_count != 101) return 1;
        for (uint32_t ch = 32; ch <= 126; ++ch) {
            if (!font.FindGlyph(ch) || !font.FindGlyph(ch)->x_advance) return 1;
        }
        for (auto ch : {U'°', U'±', U'µ', U'×', U'Ω', U'…'}) {
            if (!font.FindGlyph(ch) || !font.FindGlyph(ch)->width) return 1;
        }
        if (!canvas.Text(i + 1, {20, int16_t(10 + i * 46)}, "10:08:36   7.86V   -0.48A   45°C   100%   ±5µA   1Ω", font,
                         theme::text))
            return 1;
    }
    std::string name(250, 'w');
    name += ".wav";
    if (!canvas.AlphaMask(7, {20, 306}, assets::folder_icon, theme::folder) ||
        !canvas.Text(8, {56, 304}, "Documents", Montserrat24, theme::folder) ||
        !canvas.AlphaMask(9, {20, 348}, assets::file_icon, theme::file) ||
        !canvas.Text(10, {56, 346}, name.c_str(), Montserrat24, theme::file) ||
        !canvas.Text(11, {20, 388}, std::string(4096, 'X').c_str(), theme::body, theme::text) ||
        canvas.TruncatedTextCount() != 0 || arena.UsedBytes() < name.size() + 4096)
        return 1;
    SoftwareRasterizer raster;
    if (RenderToSurface(raster, surface, list, theme::panel) != RenderStatus::kOk) return 1;
    if (pixels[0] != Color::FromHex(0x232323).ToRgb565() ||
        pixels[315 * width + 27] != Color::FromHex(0xfdbe1a).ToRgb565() ||
        pixels[360 * width + 27] != Color::FromHex(0x43d2ff).ToRgb565())
        return 1;
    for (size_t i = 0; i < fonts.size(); ++i) {
        auto row = pixels.begin() + (10 + i * 46) * width;
        if (std::find(row, row + heights[i] * width, theme::text.ToRgb565()) == row + heights[i] * width) return 1;
    }
    if (argc == 2) {
        auto* out = std::fopen(argv[1], "wb");
        if (!out) return 1;
        std::fwrite(pixels.data(), sizeof(uint16_t), pixels.size(), out);
        std::fclose(out);
    }
}
