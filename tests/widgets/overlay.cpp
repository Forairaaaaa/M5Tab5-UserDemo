#include <widgets/overlay.h>
#include "screen.h"
#include <string>

using namespace tab5;
using hal::Input;
using namespace mcui::render;

int main()
{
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
    if (!popup.open(normal, now) || popup.open(normal, now) || !advance(80)) return 2;
    if (popup.bounds().width <= 60 || popup.bounds().width >= 600) return 3;
    const auto mid = popup.bounds();
    click(1200, 530);
    if (passed || popup.state() != Popup::Closing || popup.bounds().width != mid.width) return 4;
    if (!advance(40) || popup.bounds().width >= mid.width) return 21;
    const auto width = popup.bounds().width;
    if (!popup.open(normal, now) || popup.bounds().width != width || !advance(260) || popup.state() != Popup::Open)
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
    if (passed != 2 || !advance(120) || popup.state() != Popup::Closed || display.pixels != empty) return 8;
    auto wifi     = normal;
    wifi.closeDot = true;
    if (!popup.open(wifi, now) || !advance(40)) return 10;
    const auto moving = popup.bounds();
    send(Input::Down, moving.Right() - 30, moving.y + 26);
    if (!advance(400) || popup.state() != Popup::Opening) return 11;
    send(Input::Up, moving.Right() - 30, moving.y + 26);
    if (popup.state() != Popup::Closing || !advance(180) || !popup.open(wifi, now) || !advance(260)) return 23;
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
}
