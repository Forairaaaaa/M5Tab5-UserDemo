#include "panel_test.h"
#include "screen.h"
#include <cmath>

struct Board : PanelBoard {
    int imu = 0, power = 0, temperature = 0;
    int degrees = 40;
    void updateImuData() override
    {
        ++imu;
    }
    void updatePowerMonitorData() override
    {
        ++power;
    }
    int getCpuTemp() override
    {
        ++temperature;
        return degrees;
    }
};

// The shadow on a white background follows the Gaussian integral of the
// card's alpha. A separate black/white edge reveals the local backdrop blur.
static bool shadow_profile()
{
    using namespace mcui::render;
    TestScreen display;
    tab5::Backdrop backdrop;
    int captures = 0;
    auto draw    = [&](float depth, float progress, Rect primary, Rect secondary = {}) {
        return display.renderer->frame([&](Canvas& canvas) {
            const tab5::Backdrop::Focus focus{primary, secondary, tab5::Popup::cornerRadius, progress, progress > 0};
            return backdrop.draw(canvas, depth, focus, [&](Canvas& body, Rect box) {
                ++captures;
                // A contrasting marker at the screen edge detects any shift or tint.
                return body.FillRect(1, box, Color::FromHex(0)) &&
                       body.FillRect(2, {640, 0, 640, 720}, Color::FromHex(0xffffff)) &&
                       body.FillRect(3, {0, 0, 48, 48}, Color::FromHex(0xff00ff));
            });
        });
    };
    auto green = [&](int x, int y) { return (display.pixels[y * 1280 + x] >> 5) & 63; };
    constexpr Rect box{380, 240, 610, 200};
    std::vector<uint16_t> midway;
    for (float progress : {0.5f, 1.f, 0.5f}) {
        if (!draw(progress, progress, box)) return false;
        // Half a pixel to the first sample outside each edge. The shadow is offset down by 9.
        constexpr float white = 63;
        auto expected         = [&](float distance) {
            const float coverage = 0.5f * std::erfc(distance / (std::sqrt(2.f) * 18));
            return white * (1 - 0.5f * progress * coverage);
        };
        for (int d = 0; d < 90; ++d) {
            if (std::abs(green(800, box.Bottom() + d) - expected(d + 0.5f - 9)) > 1.01f ||
                std::abs(green(800, box.y - 1 - d) - expected(d + 0.5f + 9)) > 1.01f ||
                std::abs(green(box.Right() + d, 350) - expected(d + 0.5f)) > 1.01f)
                return false;
        }
        // The rounded corner casts less shadow. Black stays black.
        if (green(990, 440) <= green(800, 440) + 4 || green(379, 350) != 0) return false;
        if (green(639, 440) < 10 || green(639, 440) <= green(639, 463) || green(639, 488) != 0 ||
            std::abs(green(640, 540) - white) > 1)
            return false;
        if (green(640, 540) != 63 || green(639, 540) != 0 || display.pixels[47 * 1280 + 47] != 0xf81f ||
            display.pixels[47 * 1280 + 48] != 0)
            return false;
        if (progress == 0.5f) {
            if (!midway.empty() && display.pixels != midway) return false;
            midway = display.pixels;
        }
    }

    // A new card at zero progress keeps the outgoing shadow until it moves.
    backdrop.switchCard();
    constexpr Rect left{720, 240, 156, 200}, right{1090, 240, 120, 200};
    if (!draw(0.5f, 0, left, right) || green(800, 440) != ((midway[440 * 1280 + 800] >> 5) & 63)) return false;
    if (!draw(1, 1, left, right) || green(876, 350) > 49 || green(1089, 350) > 49 || green(980, 350) != 63)
        return false;
    // A geometry change alone invalidates the cache. Overlapping shadows never double-darken the gap.
    const auto first = green(876, 350);
    if (!draw(1, 1, left, {880, 240, 120, 200}) || green(876, 350) != first || green(878, 350) > 51) return false;
    return captures == 1;
}

int main(int, char** argv)
{
    if (!shadow_profile()) return 8;
    Board board;
    Replay r(board, argv);
    const auto home = r.pixels;
    r.tap(1062, 132);
    r.advance(90);
    const auto halfway = r.pixels;
    r.advance(1000);
    const auto blurred = r.pixels;
    if (halfway == home || halfway == blurred) return 1;

    // The artwork and frozen controls outside the RTC shadow never move.
    for (int y = 0; y < 720; ++y) {
        for (int x = 0; x < 120; ++x) {
            const int i = 1280 * y + x;
            if (home[i] != halfway[i] || home[i] != blurred[i]) return 2;
        }
    }
    board.powerMonitorData.busVoltage = 5.1f;
    board.degrees                     = 51;
    r.wall += 100;
    r.advance(5000);
    if (r.pixels != blurred || r.strips->stats().dirty_pixels || board.imu != 1 || board.power != 1 ||
        board.temperature != 1)
        return 3;

    r.tap(10, 15);
    r.advance(70);
    const auto closing = r.pixels;
    r.event(hal::Input::Down, 331, 173);
    r.event(hal::Input::Up, 331, 173);
    r.advance(0);
    if (!std::equal(closing.begin(), closing.begin() + 90 * 1280, r.pixels.begin())) return 4;
    r.advance(1000);
    r.advance(3000);
    if (board.imu != 1 || board.power != 1 || board.temperature != 1 || r.strips->stats().dirty_pixels) return 5;
    r.dismiss();
    if (r.pixels == home || r.pixels[0] != home[0] || board.imu != 2 || board.power != 2 || board.temperature != 2)
        return 6;

    Board current;
    current.powerMonitorData = board.powerMonitorData;
    current.degrees          = board.degrees;
    Replay fresh(current, argv);
    fresh.wall = r.wall;
    fresh.advance(1000);
    if (fresh.pixels != r.pixels) return 7;
}
