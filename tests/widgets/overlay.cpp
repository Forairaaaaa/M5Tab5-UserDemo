#include <widgets/overlay.h>
#include <views/panels/styles.h>
#include "screen.h"
#include <cmath>
#include <string>

using namespace tab5;
using hal::Input;
using namespace mcui::render;

// Force the allocator reuse that can otherwise hide the first frame of a rapid reopen.
static bool checkReversal(PopupStyle style)
{
    TestScreen display;
    Popup card;
    card.open(style, 0);
    card.update(1000);
    card.close(1000);
    card.update(1001);
    CardWarp::Layer closing, opening;
    auto draw = [&](CardWarp::Layer& layer) {
        layer.fill   = Color::FromHex(style.fill).ToPremulArgb8888();
        layer.border = Color::FromHex(style.border).ToPremulArgb8888();
        layer.source.assign(style.target.Area(), layer.fill);
        return display.renderer->frame([&](Canvas& canvas) {
            return canvas.Clear(1, Color::FromHex(0xaaaaaa)) && card.warp().draw(canvas, 200, layer, style.target, 255);
        });
    };
    if (!draw(closing) || !card.open(style, 1001)) return false;
    card.update(1002);
    opening.frame.swap(closing.frame);
    if (!draw(opening)) return false;
    const auto partial = display.pixels;
    display.renderer->invalidate();
    return draw(opening) && display.pixels == partial;
}

int main()
{
    if (!checkReversal(imuStyle) || !checkReversal(cameraStyle)) return 36;
    TestScreen display;
    Popup popup;
    Notices notices;
    auto draw = [&] {
        return display.renderer->frame(
            [&](auto& c) { return c.Clear(1, Color::FromHex(0x123456)) && popup.draw(c, 10) && notices.draw(c); });
    };
    uint32_t now = 0xffffff00u;
    auto advance = [&](uint32_t ms) {
        now += ms;
        popup.update(now);
        notices.update(now);
        return draw();
    };
    int passed = 0;
    auto send  = [&](Input::Kind kind, int16_t x, int16_t y) {
        Input event{kind, now, x, y};
        if (notices.intercept(event) || popup.intercept(event)) return;
        ++passed;
    };
    auto click = [&](int16_t x, int16_t y) {
        send(Input::Down, x, y);
        send(Input::Up, x, y);
    };
    if (!draw()) return 1;
    const auto empty = display.pixels;
    const PopupStyle normal{centered(-300, -190, 60, 60), centered(0, 0, 600, 320)};
    if (!popup.open(normal, now) || popup.open(normal, now) || !advance(72)) return 2;
    if (popup.bounds().width <= 60 || popup.bounds().width >= 600) return 3;
    const auto mid = popup.bounds();
    mcui::core::SpringState original;
    original.SetTarget(1000);
    original.Step(80, {171.35f, 20.94f, 0.5f});
    const auto opening = popup.motion();
    if (std::abs(opening.value - original.value) > 0.001f ||
        std::abs(opening.velocity * 0.9f - original.velocity) > 0.01f)
        return 30;
    click(1200, 530);
    if (passed || popup.state() != Popup::Closing || popup.bounds().width != mid.width) return 4;
    if (popup.motion().velocity != opening.velocity || !advance(160) || popup.bounds().width >= mid.width) return 21;
    const auto velocity = popup.motion().velocity;
    const auto width    = popup.bounds().width;
    if (!popup.open(normal, now) || popup.bounds().width != width || popup.motion().velocity != velocity ||
        !advance(1000) || popup.state() != Popup::Open)
        return 22;
    const auto opened = display.pixels;
    if (empty == opened) return 5;
    send(Input::Down, 1200, 530);
    send(Input::Move, 640, 360);
    send(Input::Up, 1200, 530);
    if (passed || popup.state() != Popup::Open) return 6;
    click(1200, 530);
    if (popup.state() != Popup::Closing || !advance(60)) return 7;
    click(1200, 530);
    if (passed != 2 || !advance(500) || popup.state() != Popup::Closed || display.pixels != empty) return 8;
    auto wifi     = normal;
    wifi.closeDot = true;
    if (!popup.open(wifi, now) || !advance(120)) return 10;
    // Press the displayed red close dot, which travels with the curved edge.
    const auto dot = std::find_if(display.pixels.begin(), display.pixels.end(),
                                  [](uint16_t pixel) { return (pixel >> 11) > 26 && (pixel & 31) < 15; });
    if (dot == display.pixels.end()) return 31;
    const auto index = dot - display.pixels.begin();
    send(Input::Down, index % screen.width, index / screen.width);
    if (!advance(400) || popup.state() != Popup::Opening) return 11;
    send(Input::Up, index % screen.width, index / screen.width);
    if (popup.state() != Popup::Closing || !advance(500) || !popup.open(wifi, now) || !advance(1000)) return 23;
    const auto behind = display.pixels;
    for (int i = 0; i < 4; ++i) {
        notices.show("Notice " + std::to_string(i), now, 6000);
        if (!advance(90)) return 12;
    }
    if (notices.size() != 3 || !advance(1500)) return 13;
    click(364, 60);
    if (passed != 2 || !advance(1500) || notices.size() != 2) return 14;
    send(Input::Down, 364, 60);
    if (!advance(7000) || !advance(1500) || notices.size() || display.pixels != behind) return 15;
    send(Input::Up, 364, 60);
    if (passed != 2) return 16;
    notices.show("A long message " + std::string(80, 'x') + " with a visible ending.", now);
    if (!advance(1500)) return 17;
    const auto start = display.pixels;
    if (start == behind || !advance(4200) || start == display.pixels || !notices.size()) return 18;
    if (!advance(50000) || !advance(1500) || notices.size() || display.pixels != behind) return 19;
    click(910, 226);
    if (passed != 2 || !advance(800) || popup.state() != Popup::Closed || display.pixels != empty) return 20;

    // The center of the dialog skeleton shows the fill, with no live paint or retained preview.
    const auto fill = Color::FromHex(normal.fill).ToRgb565();
    unsigned paints = 0;
    auto render     = [&](unsigned ms, uint32_t rgb, uint16_t expected) {
        now += ms;
        popup.update(now);
        if (!display.renderer->frame([&](Canvas& c) {
                return c.Clear(1, Color::FromHex(0x123456)) && popup.draw(c, 10, [&](Canvas& content, Rect target) {
                    ++paints;
                    return content.FillRect(20, target, Color::FromHex(rgb));
                });
            }))
            return false;
        const auto box = popup.bounds();
        return display.pixels[(box.y + box.height / 2) * 1280 + box.x + box.width / 2] == expected;
    };
    if (!popup.open(normal, now) || !render(60, 0xff0000, 0xf800) || !render(40, 0x0000ff, 0xf800) || paints != 1)
        return 24;
    if (!render(1000, 0x00ff00, 0x07e0) || paints != 2 || !popup.close(now)) return 25;
    if (!render(20, 0x00ff00, fill) || !render(40, 0x0000ff, fill) || paints != 2) return 26;
    if (!advance(500) || display.pixels != empty) return 27;

    auto retained          = normal;
    retained.retainPreview = true;
    if (!popup.open(retained, now) || !render(60, 0xff0000, 0xf800) || !render(1000, 0xff0000, 0xf800) || paints != 3)
        return 28;
    if (!popup.close(now) || !render(40, 0xff0000, fill) || paints != 3) return 29;
    if (!popup.open(retained, now) || !render(0, 0x0000ff, 0x001f) || paints != 4 || !popup.close(now) ||
        !render(0, 0x0000ff, fill) || paints != 4 || !advance(500))
        return 36;

    // At 1 ms the displacement is less than the spring's rest epsilon, but it has momentum.
    if (!popup.open(normal, now) || !advance(1) || !popup.close(now) || !advance(0) ||
        popup.state() != Popup::Closing || popup.motion().velocity <= 0)
        return 31;
    if (!advance(50) || popup.bounds().width <= normal.source.width || !advance(800) || popup.state() != Popup::Closed)
        return 32;

    // The launcher is still inside the growing card. Retarget without any impulse.
    if (!popup.open(normal, now) || !advance(40) || !popup.bounds().Contains({340, 170, 1, 1})) return 33;
    const auto before = popup.motion();
    if (!popup.intercept({Input::Down, now, 340, 170}, Popup::Hit::Trigger) ||
        !popup.intercept({Input::Up, now, 340, 170}, Popup::Hit::Trigger))
        return 34;
    if (popup.state() != Popup::Closing || popup.motion().value != before.value ||
        popup.motion().velocity != before.velocity)
        return 35;
}
