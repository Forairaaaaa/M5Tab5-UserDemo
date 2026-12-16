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
            return pixel(top + 20) == panel && pixel(bottom - 20) == panel &&
                   (pixel(top + tab5::cardRadius + 2) == panel) == scrolled &&
                   (pixel(bottom - tab5::cardRadius - 2) != panel) == scrolled;
        };
        if (!thumb(331, 238, 618, false) || !thumb(1075, 72, 619, false)) return 6;
        b.levels.clear();
        r.tap(250, 325);
        r.tap(746, 159);
        r.tap(994, 159);
        r.tap(250, 325);
        r.swipe(250, 568, 259);
        if (!thumb(331, 238, 618, true) || !thumb(1075, 72, 619, false)) return 7;
        r.tap(250, 563);
        r.swipe(994, 564, 96);
        if (!thumb(331, 238, 618, true) || !thumb(1075, 72, 619, true)) return 8;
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
    }
    if (b.resets.size() != 96) return 5;
}
