#include <views/home/view.h>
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

int main()
{
    const HomeView view;
    if (!checkControls(view)) return 1;
    TestScreen screen;
    tab5::HomeState state;
    auto draw = [&] { return screen.renderer->frame([&](auto& c) { return view.draw(c, state); }); };
    if (!draw()) return 2;
    const auto background = screen.pixels;
    const auto clock      = screen.region({900, 90, 150, 40});
    state.time            = "12:34:56";
    if (!draw() || screen.region({900, 90, 150, 40}) == clock) return 3;
    const auto with_clock = screen.pixels;
    state.extPort1        = true;
    if (!draw()) return 4;
    const bool port_visible = screen.pixels != with_clock;
    if (port_visible != bool(TAB5_BOARD_TAB5X)) return 4;
    state.time.clear();
    state.extPort1 = false;
    if (!draw() || screen.pixels != background) return 5;
    screen.renderer->invalidate();
    if (!draw() || screen.pixels != background) return 6;
}
