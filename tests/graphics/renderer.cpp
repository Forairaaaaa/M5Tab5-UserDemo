#include <graphics/renderer.h>
#include <graphics/theme.h>
#include <assets/images.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>
#include <string>

using namespace mcui::render;
constexpr int width = tab5::screen.width, height = tab5::screen.height;

struct Capture : tab5::Display {
    std::vector<uint16_t> pixels = std::vector<uint16_t>(width * height);
    bool fail                    = false;
    int submits                  = 0;

    void Present(const Rect& area, const Surface& src) override
    {
        ++submits;
        if (fail) return;
        for (int y = 0; y < area.height; ++y) {
            std::copy_n(src.pixels + y * src.stride_px, area.width, pixels.data() + (area.y + y) * width + area.x);
        }
    }
    bool presented() const override
    {
        return !fail;
    }
};

static Surface buffer(std::vector<uint16_t>& data)
{
    return Surface::FromBytes(data.data(), width, data.size() / width, width * 2, PixelFormat::kRgb565);
}

int main()
{
    Capture partial, full;
    std::vector<uint16_t> direct(width * height), first(width * 37), second(width * 37);
    auto reference = std::make_unique<tab5::Renderer>(full, buffer(direct));
    auto renderer  = std::make_unique<tab5::Renderer>(partial, buffer(first), buffer(second));
    std::array<uint16_t, 40 * 29> live{};
    SurfaceView view = SurfaceView::FromRgb565(live.data(), 40, 29, 40);
    uint32_t version = 1;
    int16_t x        = 120;
    bool show        = true;
    std::string label(256, '1');
    auto draw = [&](Canvas& c) {
        return c.BlitSurface(1, assets::launcher_bg, {}) &&
               c.Text(2, {36, 610}, label.c_str(), Montserrat18, tab5::theme::text) &&
               c.BlitSurface(3, view, {320, 689}, version) &&
               (!show || (c.RoundRect(4, {x, 213, 250, 145}, 16, tab5::theme::panel) &&
                          c.BlitSurface(5, assets::mouse_cursor, {x, 260})));
    };
    auto compare = [&]() {
        reference->invalidate();
        return reference->frame(draw) && renderer->frame(draw) && full.pixels == partial.pixels;
    };
    if (!compare() || !renderer->stats().full_frame) return 1;
    const int submits = partial.submits;
    if (!compare() || !compare() || partial.submits != submits || renderer->stats().status != RenderStatus::kIdle)
        return 2;
    x = 184;
    if (!compare() || renderer->stats().full_frame) return 3;
    show = false;
    if (!compare()) return 4;
    live.fill(0xf800);
    ++version;
    if (!compare() || partial.pixels[689 * width + 320] != 0xf800) return 5;
    label.assign(4096, 'a');
    if (!compare()) return 6;
    partial.fail = true;
    label        = "23:59:59";
    if (renderer->frame(draw)) return 7;
    partial.fail = false;
    if (!compare() || !renderer->stats().full_frame) return 8;
    label.assign(20000, 'b');
    if (renderer->frame(draw)) return 9;
    label = "0:00:00";
    if (!compare() || !renderer->stats().full_frame) return 10;
    std::printf("renderer %zu bytes, %d strip submissions\n", sizeof(tab5::Renderer), partial.submits);
}
