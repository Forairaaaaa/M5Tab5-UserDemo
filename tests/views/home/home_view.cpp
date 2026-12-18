#include <views/home/view.h>
#include <views/format.h>
#include "screen.h"
#include <cstdio>

using tab5::HomeView;
using enum HomeView::Control;

static bool checkControls(const HomeView& view)
{
    struct Hit {
        mcui::render::Point point;
        HomeView::Control expected;
    };
    // Replay taps in screen coordinates, independently of the view's layout helpers.
    constexpr Hit taps[] = {
        {{1145, 536}, Brighter},
        {{1239, 536}, Dimmer},
        {{1145, 674}, Louder},
        {{1239, 674}, Quieter},
        {{925, 287}, Charge},
        {{925, 179}, QuickCharge},
        {{533, 424}, External5V},
        {{438, 333}, Usb5V},
        {{257, 169}, Antenna},
        {{331, 173}, Wifi},
        {{1062, 132}, Rtc},
        {{1202, 41}, Off},
        {{1202, 115}, Touch},
        {{1202, 188}, Shake},
        {{1202, 262}, Alarm},
        {{594, 660}, Sd},
        {{1053, 245}, Gpio},
        {{1137, 365}, Serial},
        {{486, 49}, Mic},
        {{330, 661}, Headphone},
        {{865, 639}, Music},
        {{1238, 370}, Camera},
        {{640, 523}, P4},
        {{640, 598}, P4},
        {{810, 520}, Flash},
        {{810, 567}, Psram},
        {{899, 527}, None},
        {{940, 558}, None},
        {{941, 558}, Imu},
        {{1011, 487 + TAB5_BOARD_TAB5X}, None},
        {{1011, 488 + TAB5_BOARD_TAB5X}, Imu},
        {{1011, 558}, Imu},
        {{1011, 627 + TAB5_BOARD_TAB5X}, Imu},
        {{1011, 628 + TAB5_BOARD_TAB5X}, None},
        {{1080, 558}, Imu},
        {{1081, 558}, None},
        {{1104, 535}, None},
        {{615, 442}, None},
        {{640, 360}, None},
        {{145, 510}, TAB5_BOARD_TAB5X ? Port1 : None},
        {{42, 540}, TAB5_BOARD_TAB5X ? I2c : None},
        {{135, 589}, TAB5_BOARD_TAB5X ? None : I2c},
    };
    for (const auto& tap : taps) {
        if (view.hit(tap.point) != tap.expected) {
            std::fprintf(stderr, "Unexpected control at (%d, %d)\n", tap.point.x, tap.point.y);
            return false;
        }
    }
    return true;
}

static bool checkReadouts(const HomeView& view)
{
    using tab5::format_axis;
    if (format_axis('X', -0.04f) != "X: 0.0" || format_axis('X', -0.05f) != "X:-0.1") return false;
    TestScreen screen;
    tab5::HomeState state;
    auto draw = [&](float value) {
        state.voltage = tab5::format_power(std::abs(value), 'V');
        state.current = tab5::format_power(value, 'A');
        state.axes    = {format_axis('X', value), format_axis('Y', value), format_axis('Z', value)};
        return screen.renderer->frame([&](auto& canvas) { return view.draw(canvas, state); });
    };
    // Compare the decimal points and units across both a sign change and narrow/wide digits.
    auto fixed = [&] {
        return std::array{screen.region({792, 14, 5, 54}), screen.region({825, 14, 15, 54}),
                          screen.region({1051, 504, 4, 19}), screen.region({982, 569, 4, 19}),
                          screen.region({1051, 596, 4, 19})};
    };
    if (!draw(-1.11f)) return false;
    // The printed V: and A: sit at different heights on the two launcher backgrounds.
    for (int top : {14, 45}) {
        auto inkBottom = [&](int left, int right) {
            for (int y = top + 21; y >= top; --y) {
                for (int x = left; x < right; ++x) {
                    if (screen.pixels[y * tab5::screen.width + x] != 0xffff) return y;
                }
            }
            return -1;
        };
        const int prefix = inkBottom(744, 762), digits = inkBottom(770, 825), unit = inkBottom(825, 840);
        if (prefix < 0 || digits != prefix || unit != prefix) {
            std::fprintf(stderr, "Power monitor ink bottoms: label %d, value %d, unit %d\n", prefix, digits, unit);
            return false;
        }
    }
    const auto markers = fixed();
    const auto amps = screen.region({768, 46, 57, 22}), x = screen.region({1019, 504, 47, 19});
    return draw(8.88f) && fixed() == markers && screen.region({768, 46, 57, 22}) != amps &&
           screen.region({1019, 504, 47, 19}) != x;
}

static bool checkClock()
{
    using namespace mcui::render;
    constexpr std::time_t midnight = 1798732800;  // 2027-01-01 in Asia/Shanghai.
    constexpr Rect face{925, 100, 100, 22}, prefix{925, 100, 85, 22};
    TestScreen screen;
    tab5::HomeClock clock;
    auto draw = [&] { return screen.renderer->frame([&](auto& canvas) { return clock.draw(canvas); }); };

    // A normal tick moves only the ones digit. Replaying a pose must be idempotent.
    constexpr uint32_t start = 0xffffffd0u;
    if (!clock.update(start - 1000, midnight - 2, false) || !draw()) return false;
    const auto before = screen.region(face), fixed = screen.region(prefix);
    if (!clock.update(start, midnight - 1, false) || !draw() || screen.region(face) != before) return false;
    if (!clock.update(start + 64, midnight - 1, false) || !draw() || screen.region(prefix) != fixed) return false;
    const auto rolling = screen.region(face);
    if (rolling == before || !draw() || screen.renderer->stats().dirty_pixels) return false;
    if (!clock.update(start + 500, midnight - 1, false) || !draw() || screen.region(face) == rolling) return false;

    // Carries use only valid old/new digits, including the 5 -> 0 tens and 23 -> 00 hours.
    const auto firstColon = screen.region({955, 100, 5, 22}), secondColon = screen.region({990, 100, 5, 22});
    for (uint32_t ms = 0; ms <= 480; ms += 16) {
        clock.update(start + 1000 + ms, midnight, false);
        if (!draw() || screen.region({955, 100, 5, 22}) != firstColon ||
            screen.region({990, 100, 5, 22}) != secondColon)
            return false;
        StaticDisplayList<16> commands;
        Canvas canvas(commands.List(), tab5::screen);
        if (!clock.draw(canvas)) return false;
        for (size_t i = 0; i < commands.List().Count(); ++i) {
            const auto& cmd = commands.List().Data()[i];
            if (cmd.type != CmdType::kText || cmd.payload.text.text_len != 1) continue;
            const auto& text = cmd.payload.text;
            if (text.text[0] == ':') continue;
            const int column = (text.origin.x - face.x) / 15;
            if (column < 0 || column >= 6 || (text.text[0] != '0' && text.text[0] != "235959"[column])) return false;
        }
    }
    const auto settled = screen.pixels;
    if (clock.update(start + 1500, midnight, false)) return false;
    // A discontinuity snaps, and reduced motion skips even a single tick.
    return clock.update(start + 1600, midnight - 1, false) && draw() && screen.pixels != settled &&
           clock.update(start + 1700, midnight, true) && draw() && screen.pixels == settled;
}

int main()
{
    const HomeView view;
    if (!checkControls(view)) return 1;
    if (!checkClock()) return 7;
    if (!checkReadouts(view)) return 8;
    TestScreen screen;
    tab5::HomeState state;
    auto draw = [&] { return screen.renderer->frame([&](auto& c) { return view.draw(c, state); }); };
    if (!draw()) return 2;
    const auto background = screen.pixels;
    const auto clock      = screen.region({900, 90, 150, 40});
    state.clock.update(0, 1735689600, false);
    if (!draw() || screen.region({900, 90, 150, 40}) == clock) return 3;
    const auto with_clock = screen.pixels;
    state.extPort1        = true;
    if (!draw()) return 4;
    const bool port_visible = screen.pixels != with_clock;
    if (port_visible != bool(TAB5_BOARD_TAB5X)) return 4;
    state.clock    = {};
    state.extPort1 = false;
    if (!draw() || screen.pixels != background) return 5;
    screen.renderer->invalidate();
    if (!draw() || screen.pixels != background) return 6;
}
