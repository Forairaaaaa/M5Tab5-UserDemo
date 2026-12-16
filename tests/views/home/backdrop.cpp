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

// A Gaussian-filtered step is the normal CDF. Check both axes independently
// at the native resolution, allowing one green channel code for RGB565.
static bool gaussian_profile()
{
    using namespace mcui::render;
    TestScreen display;
    tab5::Backdrop backdrop;
    int captures = 0;
    for (float progress : {0.5f, 1.f, 0.5f}) {
        if (!display.renderer->frame([&](Canvas& canvas) {
                return backdrop.draw(canvas, progress, [&](Canvas& body, Rect box) {
                    ++captures;
                    return body.FillRect(1, box, Color::FromHex(0)) &&
                           body.FillRect(2, {640, 360, 640, 360}, Color::FromHex(0xffffff));
                });
            }))
            return false;
        const float sigma = 6 * progress * (1 - 0.04f * progress);
        for (int d = -18; d < 18; ++d) {
            const float expected = 31.5f * (1 + std::erf((d + 0.5f) / (std::sqrt(2.f) * sigma)));
            for (int idx : {500 * 1280 + 640 + d, (360 + d) * 1280 + 850}) {
                if (std::abs(((display.pixels[idx] >> 5) & 63) - expected) > 1.1f) return false;
            }
        }
    }
    return captures == 1;
}

// Detail in an unobstructed region of the schematic, away from the frame and card.
static int contrast(const std::vector<uint16_t>& pixels)
{
    int sum = 0;
    for (int y = 100; y < 580; ++y) {
        for (int x = 60; x < 300; ++x) {
            const auto* p = &pixels[y * 1280 + x];
            sum += std::abs(((p[0] >> 5) & 63) - ((p[1] >> 5) & 63));
        }
    }
    return sum;
}

int main(int, char** argv)
{
    if (!gaussian_profile()) return 8;
    Board board;
    Replay r(board, argv);
    const auto home = r.pixels;
    r.tap(1062, 132);
    r.advance(90);
    const auto halfway = contrast(r.pixels);
    r.advance(1000);
    const auto blurred = r.pixels;
    if (contrast(home) <= halfway || halfway <= contrast(blurred)) return 1;

    // Both sides retreat equally, keeping the card in screen coordinates.
    const auto edge = blurred[0];
    const auto* row = blurred.data() + 360 * 1280;
    if (home[0] != edge || row[5] != edge || row[1274] != edge || row[40] == edge || row[1239] == edge) return 2;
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
