#include "panel_test.h"
struct Board : PanelBoard {
    bool power = true;
    int starts = 0, stops = 0, internal = 0, external = 0, writes = 0;
    void initPortAI2c() override
    {
        ++starts;
    }
    void deinitPortAI2c() override
    {
        ++stops;
    }
    bool getExt5vEnable() override
    {
        return power;
    }
    void setExt5vEnable(bool value) override
    {
        power = value;
        ++writes;
    }
    void setExtPort1PowerEnable(bool) override
    {
        std::abort();
    }
    std::vector<uint8_t> i2cScan(bool local) override
    {
        if (starts != stops + 1) std::abort();
        if (local) {
            ++internal;
            return {0x10, 0x18, 0x34, 0x51, 0x68, 0x76};
        }
        if (!power) std::abort();
        ++external;
        return {0x29, 0x3c, 0x29, 0xff};
    }
};

int main(int, char** argv)
{
    constexpr int x = TAB5_BOARD_TAB5X ? 42 : 135, y = TAB5_BOARD_TAB5X ? 540 : 589;
    Board b;
    {
        Replay r(b, argv);
        r.open(x, y);
        if (!b.internal || b.external || b.starts != 1) return 1;
        auto rounded = [&](int left, int top, int right, int bottom) {
            const auto at       = [&](int x, int y) { return r.pixels[y * 1280 + x]; };
            const auto surround = at(31, 300);
            return at(left, top) == surround && at(right, top) == surround && at(left, bottom) == surround &&
                   at(right, bottom) == surround && at(left + 12, top + 1) != surround;
        };
        if (!rounded(44, 249, 523, 506)) return 10;
        r.save("i2c_internal");
        auto internal = r.pixels;
        r.tap(72, 215);
        r.advance(420);
        if (!tones.empty() || b.writes || r.pixels != internal) return 2;
        r.tap(184, 216);
        if (!rounded(44, 249, 523, 506) || !rounded(44, 191, 99, 238)) return 11;
        r.save("i2c_port_a");
        r.advance(299);
        if (b.external != 1) return 3;
        r.advance(1);
        if (b.external != 2) return 4;
        r.tap(72, 215);
        for (int i = 0; i < 100; ++i) {
            r.advance(50);
            if (i == 27) r.save("i2c_power_off");
        }
        if (b.writes != 1 || b.power || b.external != 2) return 5;
        if (!rounded(44, 191, 99, 238)) return 12;
        r.tap(72, 215);
        if (!b.power || b.writes != 2 || b.external != 3) return 6;
        r.tap(384, 216);
        for (int i = 0; i < 100; ++i) r.advance(50);
        r.tap(72, 215);
        r.advance(400);
        if (r.pixels != internal || b.writes != 2 || tones != std::vector<int>{84, 84, 87, 87}) return 7;
        int count = b.internal;
        r.dismiss();
        if (b.stops != 1 || b.internal != count || b.external != 3) return 8;
        r.open(x, y);
    }
    if (b.starts != 2 || b.stops != 2) return 9;
}
