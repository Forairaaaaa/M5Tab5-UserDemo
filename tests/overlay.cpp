#include <ui/widgets/overlay.h>
#include <ui/core/renderer.h>
#include <algorithm>
#include <memory>
#include <vector>

using namespace ui;
using hal::Input;
using namespace mcui::render;
using Pixels = std::vector<uint16_t>;

struct Screen : Display {
    Pixels pixels = Pixels(screen.Area());
    void Present(const Rect&, const Surface&) override
    {
    }
    bool presented() const override
    {
        return true;
    }
};

int main()
{
    Screen display;
    auto surface  = Surface::FromBytes(display.pixels.data(), 1280, 720, 2560, PixelFormat::kRgb565);
    auto renderer = std::make_unique<Renderer>(display, surface);
    Popup popup;
    Notices notices;
    auto draw = [&] {
        return renderer->frame(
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
    click(1200, 530);
    if (passed || !advance(1200) || popup.state() != Popup::Open) return 4;
    const auto opened = display.pixels;
    if (empty == opened) return 5;
    send(Input::Down, 1200, 530);
    send(Input::Move, 640, 360);
    send(Input::Up, 1200, 530);
    if (passed || popup.state() != Popup::Open) return 6;
    click(1200, 530);
    if (popup.state() != Popup::Closing || !advance(400) || popup.open(normal, now)) return 7;
    click(1200, 530);
    if (passed || !advance(400) || popup.state() != Popup::Closed || display.pixels != empty) return 8;
    click(1200, 530);
    if (passed != 2) return 9;
    auto pinned         = normal;
    pinned.closeDot     = true;
    pinned.closeOutside = false;
    if (!popup.open(pinned, now) || !advance(1500)) return 10;
    click(1200, 530);
    if (passed != 2 || popup.state() != Popup::Open) return 11;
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
