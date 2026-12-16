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
    int captures      = 0;
    const auto swatch = Color::FromHex(0x986868);
    std::vector<uint16_t> midway;
    for (float progress : {0.5f, 1.f, 0.5f}) {
        if (!display.renderer->frame([&](Canvas& canvas) {
                return backdrop.draw(canvas, progress, [&](Canvas& body, Rect box) {
                    ++captures;
                    return body.FillRect(1, box, Color::FromHex(0)) &&
                           body.FillRect(2, {640, 360, 480, 360}, Color::FromHex(0xffffff)) &&
                           body.FillRect(3, {40, 10, 320, 320}, swatch) &&
                           body.FillRect(4, {400, 10, 320, 320}, Color::FromHex(0xfe610d));
                });
            }))
            return false;
        const float scale = 1 - 0.04f * progress;
        const float sigma = 30 * progress * scale;
        const float tint  = 0.30f * progress;
        auto step         = [&](float d) {
            const float white = 0.5f * (1 + std::erf(d / (std::sqrt(2.f) * sigma)));
            return 63 * (tint + (1 - tint) * white);
        };
        auto green        = [&](int x, int y) { return (display.pixels[y * 1280 + x] >> 5) & 63; };
        const float right = 640 + 480 * scale;
        for (int d = -90; d < 90; ++d) {
            // The center is stationary while the far edge tracks the scale.
            const int x = int(right) + d;
            if (std::abs(green(640 + d, 550) - step(d + 0.5f)) > 1.1f ||
                std::abs(green(900, 360 + d) - step(d + 0.5f)) > 1.1f ||
                std::abs(green(x, 550) - step(right - x - 0.5f)) > 1.1f)
                return false;
        }
        if (progress == 0.5f) {
            if (!midway.empty() && display.pixels != midway) return false;
            midway = display.pixels;
        }
        // Check the saturation gain and white overlay independently of the Gaussian edges.
        const auto patch = display.region({200, 160, 40, 40});
        float meanRed = 0, meanBlue = 0;
        for (auto p : patch) {
            meanRed += p >> 11;
            meanBlue += p & 31;
        }
        const auto source  = swatch.ToRgb565();
        const float chroma = (source >> 11) - (source & 31);
        if (std::abs((meanRed - meanBlue) / patch.size() - chroma * (1 + 0.8f * progress) * (1 - tint)) > 0.05f)
            return false;
        // Blue in this saturated orange clips to zero before the white layer.
        if (std::abs((display.pixels[180 * 1280 + 560] & 31) - 31 * tint) > 1) return false;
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

    // The exposed margin continues the light artwork beneath the same tint.
    if (((blurred.front() >> 5) & 63) < 50 || ((blurred.back() >> 5) & 63) < 50) return 2;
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
