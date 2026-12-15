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
        b.levels.clear();
        r.tap(250, 325);
        r.tap(746, 159);
        r.tap(994, 159);
        r.tap(250, 325);
        r.swipe(250, 568, 259);
        r.tap(250, 563);
        r.swipe(994, 564, 96);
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
