#include "panel_test.h"
#include "screen.h"
#include <assets/images.h>
#include <display/backdrop.h>

using namespace mcui::render;

int main(int, char** argv)
{
    TestScreen display;
    unsigned captures = 0;
    bool marker       = true;
    tab5::Backdrop layer;
    auto draw = [&](float depth, Rect primary = {}, Rect secondary = {}) {
        const tab5::Backdrop::Focus focus{primary, secondary, 24, depth, true};
        return display.renderer->frame([&](Canvas& canvas) {
            return layer.draw(canvas, depth, focus, [&](Canvas& c, Rect) {
                ++captures;
                return c.BlitSurface(1, assets::launcher_bg, {}) &&
                       (!marker || c.FillRect(2, {592, 320, 96, 80}, Color::FromHex(0xff00ff)));
            });
        });
    };
    // A press before the warm-up task publishes its first level still freezes the home.
    if (!draw(0.2f) || !draw(1) || captures != 1) return 1;
    layer = {};
    tab5::prepare_backdrop();
    if (!draw(0.01f)) return 2;
    const auto raw = display.pixels;
    std::vector<TestScreen::Pixels> levels;
    for (int i = 0; i <= 6; ++i) {
        if (!draw(i / 6.f)) return 3;
        if (i && display.pixels == levels.back()) return 4;
        levels.push_back(display.pixels);
    }
    if (captures != 2 || display.pixels.front() == raw.front()) return 5;
    const auto magenta = display.pixels[360 * 1280 + 640];
    if ((magenta >> 11) < 27 || (magenta & 31) < 27 || ((magenta >> 5) & 63) > 8) return 6;
    marker = false;
    for (int i = 6; i >= 0; --i) {
        if (!draw(i / 6.f) || display.pixels != levels[i]) return 7;
    }
    if (captures != 2) return 8;
    // Removed controls must not survive on a cached level, even after skipping levels.
    layer = {};
    if (!draw(1) || display.pixels[360 * 1280 + 640] == magenta) return 9;
    auto clear = display.pixels;
    const Rect left{180, 220, 360, 180}, right{720, 160, 400, 320};
    if (!draw(1, left, right)) return 10;
    const auto pair = display.pixels;
    if (!draw(1, left) || display.pixels == pair) return 11;
    for (int y = 0; y < 720; ++y) {
        const auto a = pair.begin() + 1280 * y;
        if (!std::equal(a, a + 620, display.pixels.begin() + 1280 * y)) return 12;
        if (pair[1280 * y + 635] != clear[1280 * y + 635]) return 13;
    }
    if (!draw(1, left, right) || display.pixels != pair || !draw(1, left, right) ||
        display.renderer->stats().dirty_pixels)
        return 14;
    layer = {};
    PanelBoard board;
    Replay r(board, argv);
    auto home = r.pixels;
    r.tap(331, 173);
    r.advance(80);
    r.save("opening");
    r.advance(950);
    r.save("wifi");
    auto steady = r.pixels;
    r.wall += 180;
    r.advance(1800);
    if (steady != r.pixels || r.strips->stats().dirty_pixels) return 15;
    r.tap(20, 680);
    r.advance(80);
    r.tap(1062, 132);
    r.advance(75);
    r.save("switch");
    r.advance(1200);
    r.save("rtc");
    r.dismiss();
    r.open(1053, 245);
    r.save("gpio");
    r.dismiss();
    if (r.pixels == home) return 16;
    Replay fresh(board, argv);
    fresh.wall = r.wall;
    fresh.advance(1000);
    if (fresh.pixels != r.pixels) return 17;
}
