#include "panel_test.h"
#include "screen.h"
#include <assets/images.h>
#include <display/backdrop.h>
#include <cmath>

using namespace mcui::render;

int main(int, char** argv)
{
    TestScreen display;
    unsigned paints = 0, frames = 0;
    bool marker = true;
    tab5::Backdrop layer;
    auto green = [&](int x, int y) { return (display.pixels[y * 1280 + x] >> 5) & 63; };
    auto draw  = [&](float depth, Rect primary = {}, Rect secondary = {}, float progress = -1, float velocity = 0,
                    bool closing = false, Rect destination = {}, Rect secondTarget = {}) {
        const tab5::Backdrop::Focus focus{primary,     secondary, tab5::cardRadius, progress < 0 ? depth : progress,
                                          true,        velocity,  closing,          destination,
                                          secondTarget};
        ++frames;
        return display.renderer->frame([&](Canvas& canvas) {
            return layer.draw(canvas, depth, focus, [&](Canvas& c, Rect) {
                ++paints;
                return c.BlitSurface(1, assets::launcher_bg, {}) &&
                       (!marker || (c.FillRect(2, {576, 296, 128, 150}, Color::FromHex(0)) &&
                                    c.FillRect(3, {640, 296, 64, 150}, Color::FromHex(0xffffff))));
            });
        });
    };
    // During warm-up replay the presenter's frozen commands, keeping the same
    // artwork on screen without replacing it with a full-screen snapshot.
    if (!draw(0) || !draw(0.2f) || display.renderer->stats().dirty_pixels || !draw(1) ||
        display.renderer->stats().dirty_pixels)
        return 1;
    if (paints != frames) return 35;
    layer = {};
    tab5::prepare_backdrop();
    if (!draw(0.01f)) return 2;
    const auto raw = display.pixels;
    // The vertical step at x=640 cuts across the moving shadow. Frozen
    // controls participate in the same Gaussian as the static artwork.
    constexpr Rect box{420, 142, 440, 200};
    std::vector<TestScreen::Pixels> levels;
    for (int i = 0; i <= 6; ++i) {
        const float progress = i / 6.f;
        if (!draw(progress) || display.pixels != raw) return 3;
        if (!draw(progress, box)) return 4;
        if (!std::equal(raw.begin(), raw.begin() + 80 * 1280, display.pixels.begin())) return 5;
        for (int d = 0; d < 65; ++d) {
            const float amount = progress * 0.5f * std::erfc((d + 0.5f - 9) / (std::sqrt(2.f) * 18));
            const float sigma  = 1.8f * std::min(1.f, 2 * amount);
            const float white  = 63 * (1 - 0.5f * amount);
            float sum          = 1;
            if (sigma > 0) {
                for (int k = 1; k <= 8; ++k) sum += 2 * std::exp(-0.5f * k * k / (sigma * sigma));
            }
            // The first pixel on the dark side receives half the off-center mass.
            const float edge = white * (1 - 1 / sum) / 2;
            if (std::abs(green(639, box.Bottom() + d) - edge) > 2 ||
                std::abs(green(640, box.Bottom() + d) - (white - edge)) > 2 ||
                std::abs(green(675, box.Bottom() + d) - white) > 1.25f)
                return 6;
        }
        levels.push_back(display.pixels);
    }
    // The same rectangle can be moving, reversing or at rest. Only the
    // blur radius changes with speed, even if no geometry changed.
    if (!draw(1, box, {}, 1, 5) || green(639, 342) || green(675, 342) >= 48) return 19;
    auto fast = display.pixels;
    if (!draw(1, box, {}, 1, -5) || display.pixels != fast || display.renderer->stats().dirty_pixels) return 20;
    if (!draw(1, box, {}, 1, 0.75f) || green(639, 342) == 0) return 21;
    // Rendering the same spring sample twice must not advance the ramp.
    if (!draw(1, box, {}, 1, 0.75f) || display.renderer->stats().dirty_pixels) return 23;
    const int edge = green(639, 342);
    if (!draw(1, box) || green(639, 342) <= edge || display.pixels != levels.back()) return 22;
    if (!draw(1, box, {}, 1, -0.1f, true) || display.pixels != fast) return 24;
    if (!draw(1, box) || display.pixels != levels.back()) return 25;
    // Late spring samples share the destination shadow. A larger move
    // must invalidate it, even at identical strength.
    if (!draw(1, {416, 148, 444, 196}, {}, 1.005f, 0.02f, false, box) || display.renderer->stats().dirty_pixels ||
        display.pixels != levels.back())
        return 26;
    if (!draw(1, {410, 148, 450, 196}, {}, 1.005f, 0.02f, false, box) || !display.renderer->stats().dirty_pixels ||
        display.pixels == levels.back())
        return 27;
    if (!draw(1, box) || display.pixels != levels.back()) return 28;
    // Switching exposes the former card's interior. Its shadow must
    // remain there while the new card starts at zero progress.
    layer.switchCard();
    if (!draw(1, {880, 100, 200, 400}, {}, 0) || green(675, 300) >= 45) return 18;
    layer.switchCard();
    for (int i = 6; i >= 0; --i) {
        if (!draw(i / 6.f, box) || display.pixels != levels[i]) return 7;
    }
    // Only one extra paint to prepare the shadow source, even across switches.
    if (paints != frames + 1) return 8;
    // Erase both the original marker and its entire filter footprint.
    layer  = {};
    marker = false;
    if (!draw(1, box)) return 9;
    auto restored = display.pixels;
    tab5::prepare_backdrop();
    layer = {};
    if (!draw(1, box) || display.pixels != restored || !draw(1)) return 9;
    // The worker stores only the perimeter. Folding it back over the
    // frozen home must match the on-demand convolution exactly.
    layer = {};
    if (!draw(1, box, {}, 1, 0, false, box) || display.pixels != restored) return 30;
    if (!draw(1, box, {}, 1, 0, false, box) || display.renderer->stats().dirty_pixels) return 31;
    layer = {};
    if (!draw(1)) return 32;
    auto clear = display.pixels;
    const Rect left{180, 220, 360, 180}, right{720, 160, 400, 320};
    if (!draw(1, left, right)) return 10;
    const auto pair = display.pixels;
    if (!draw(1, {184, 221, 360, 180}, {716, 155, 402, 321}, 1.005f, 0.03f, false, left, right) ||
        display.renderer->stats().dirty_pixels || display.pixels != pair)
        return 29;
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
    struct Board : PanelBoard {
        uint8_t brightness = 100;
        void setDisplayBrightness(uint8_t value) override
        {
            brightness = value;
        }
        uint8_t getDisplayBrightness() override
        {
            return brightness;
        }
    } board;
    Replay r(board, argv);
    // Interrupt a clock roll. The frozen backdrop should contain complete digits.
    ++r.wall;
    r.advance(1000);
    r.advance(64);
    auto home = r.pixels;
    r.tap(331, 173);
    r.advance(80);
    r.save("opening");
    r.advance(950);
    r.save("wifi");
    auto steady = r.pixels;
    r.dismiss();
    r.open(331, 173);
    if (r.pixels != steady) return 39;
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

    // Interrupt both closing springs. Like the device, process the next
    // tap on the first frame boundary after the requested delay.
    fresh.open(331, 173);
    const auto ap = fresh.pixels;
    fresh.dismiss();
    for (int frame : {17, 35, 52}) {
        auto tap = [&](int x, int y, int wait) {
            fresh.tap(x, y);
            for (int elapsed = 1; elapsed < wait; elapsed += frame) fresh.advance(frame);
        };
        tap(331, 173, 85);
        tap(18, 680, 58);
        tap(1062, 132, 70);
        tap(18, 680, 43);
        tap(331, 173, 940);
        if (fresh.pixels != ap) return 33;
        tap(18, 680, 520);
        if (fresh.pixels != r.pixels) return 34;
    }

    // The setting changes immediately on a second tap. Its readout stays
    // frozen until dismissal, even when another card interrupts the close.
    auto readout = [&] {
        TestScreen::Pixels result;
        for (int y = 430; y < 500; ++y) {
            auto end = fresh.pixels.begin() + (y + 1) * 1280;
            result.insert(result.end(), end - 92, end);
        }
        return result;
    };
    const auto original = readout();
    fresh.open(331, 173);
    fresh.tap(18, 680);
    fresh.advance(50);
    fresh.tap(1239, 536);
    if (board.brightness != 80 || readout() != original) return 36;
    fresh.tap(1053, 245);
    fresh.advance(1000);
    if (readout() != original) return 37;
    fresh.dismiss();
    if (readout() == original) return 38;
}
