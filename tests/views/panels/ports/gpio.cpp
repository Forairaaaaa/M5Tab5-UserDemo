#include "panel_test.h"

struct Board : PanelBoard {
    std::vector<int> resets, outputs, levels;
    void gpioReset(uint8_t pin) override
    {
        resets.push_back(pin);
    }
    void gpioInitOutput(uint8_t pin) override
    {
        outputs.push_back(pin);
    }
    void gpioSetLevel(uint8_t pin, bool high) override
    {
        levels.push_back(pin + (high ? 100 : 0));
    }
};

int main(int, char** argv)
{
    Board b;
    const std::vector<int> pins = {49, 50, 0,  1,  54, 53, 18, 19, 5, 38, 7,  3,
                                   2,  47, 16, 17, 45, 52, 37, 6,  4, 48, 35, 51};
    {
        Replay r(b, argv);
        auto before = r.pixels;
        r.open(1053, 245);
        r.save("gpio");
        if (b.outputs != pins || b.resets != pins || b.levels != pins) return 1;
        auto thumb = [&](int x, int top, int bottom, bool scrolled) {
            const auto pixel = [&](int y) { return r.pixels[y * 1280 + x]; };
            const auto panel = r.pixels[(top + 20) * 1280 + x - 12];
            return pixel(top + 65) == panel && pixel(bottom - 20) == panel && (pixel(top + 80) == panel) == scrolled &&
                   (pixel(bottom - 40) != panel) == scrolled;
        };
        if (!thumb(331, 238, 618, false) || !thumb(1075, 72, 619, false)) return 6;
        auto header = [&](int left, int top, int width) {
            std::vector<uint16_t> data;
            for (int y = top + 10; y < top + 43; ++y) {
                auto start = r.pixels.begin() + y * 1280 + left + 16;
                data.insert(data.end(), start, start + width - 32);
            }
            return data;
        };
        auto ext  = [&] { return header(66, 238, 273); };
        auto mbus = [&] { return header(563, 72, 520); };
        b.levels.clear();
        const auto idle    = r.pixels;
        const auto ext_low = ext(), mbus_low = mbus();
        r.event(hal::Input::Down, 250, 325);
        r.advance(16);
        if (idle == r.pixels || !b.levels.empty()) return 9;
        r.event(hal::Input::Cancel, 250, 325);
        r.advance(16);
        r.tap(112, 321);       // pin label
        r.swipe(994, 99, 30);  // fixed header
        if (idle != r.pixels || !b.levels.empty()) return 10;

        // Catch the coasting MBUS list directly over a button. No press, level or tone.
        r.event(hal::Input::Down, 994, 420);
        r.advance(20);
        r.event(hal::Input::Move, 994, 390);
        r.event(hal::Input::Up, 994, 390);
        r.advance(0);
        const auto lifted = r.pixels;
        r.advance(32);
        if (r.pixels == lifted || !thumb(331, 238, 618, false) || mbus() != mbus_low) return 17;
        const auto caught = r.pixels;
        r.event(hal::Input::Down, 994, 175);
        r.advance(48);
        if (r.pixels != caught) return 18;
        r.event(hal::Input::Up, 994, 175);
        r.advance(80);
        if (r.pixels != caught || !b.levels.empty() || !tones.empty()) return 19;
        r.swipe(994, 180, 340);
        if (r.pixels == idle || !thumb(1075, 72, 619, false)) return 20;
        r.advance(500);
        if (r.pixels != idle) return 21;

        r.tap(250, 325);
        if (ext() == ext_low || mbus() != mbus_low) return 11;
        r.tap(746, 159);
        const auto mbus_one = mbus();
        r.tap(994, 159);
        const auto mbus_two = mbus();
        if (mbus_one == mbus_low || mbus_one == mbus_two) return 12;
        r.save("gpio_high");
        r.tap(250, 325);
        r.swipe(250, 568, 521);
        const auto partial = r.pixels;
        r.tap(250, 274);  // The first button has scrolled underneath the title.
        if (r.pixels != partial || b.levels.size() != 4) return 13;
        r.swipe(250, 568, 259);
        r.advance(500);
        if (!thumb(331, 238, 618, true) || !thumb(1075, 72, 619, false) || ext() != ext_low) return 7;
        r.tap(250, 563);
        r.swipe(994, 564, 96);
        r.advance(500);
        if (!thumb(331, 238, 618, true) || !thumb(1075, 72, 619, true) || mbus() != mbus_two) return 8;
        r.save("gpio_bottom");
        r.tap(994, 563);
        r.tap(746, 563);
        if (b.levels != std::vector<int>{149, 117, 118, 49, 153, 116, 151}) return 2;
        if (tones != std::vector<int>{87, 87, 87, 84, 87, 87, 87}) return 3;
        r.dismiss(442, 326);
        auto twice = pins;
        twice.insert(twice.end(), pins.begin(), pins.end());
        if (progressions != 2 || b.resets != twice || before != r.pixels) return 4;
        r.open(1053, 245);
        if (r.pixels != idle) return 14;
        b.levels.clear();
        for (int i = 0; i < 5; ++i) r.tap(255, 321 + i * 63);
        r.swipe(255, 550, 300);
        r.advance(500);
        r.tap(255, 573);
        for (int x : {999, 743}) {
            for (int i = 0; i < 7; ++i) r.tap(x, 158 + i * 69);
            r.swipe(x, 550, 180);
            r.advance(500);
            r.tap(x, 503);
            r.tap(x, 572);
            r.swipe(x, 180, 550);
            r.advance(500);
        }
        if (b.levels.size() != pins.size()) return 15;
        for (size_t i = 0; i < pins.size(); ++i) {
            if (b.levels[i] != pins[i] + 100) return 16;
        }
        r.save("gpio_all");
    }
    if (b.resets.size() != 96) return 5;
}
