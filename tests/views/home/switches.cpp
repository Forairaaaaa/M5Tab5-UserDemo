#include <views/home/presenter.h>
#include "screen.h"
#include <audio/tones.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace mcui::render;
static int tones;
static std::vector<int> melody;

void audio::play_tone_from_midi(int, double)
{
}
void audio::play_next_tone_progression(double)
{
}
void audio::play_random_tone(int, double)
{
    ++tones;
}
void audio::play_melody(const std::vector<int>& notes, double)
{
    melody.insert(melody.end(), notes.begin(), notes.end());
}

struct Board : hal::HalBase {
    int requests = 0;
    bool startWifiAp() override
    {
        ++requests;
        return !deny;
    }
    bool charge = true, quick = false, ext = true, usb = true, port = false, antenna = false;
    bool a = false, c = false, jack = false, deny = false;
    std::string writes;
    bool getChargeEnable() override
    {
        return charge;
    }
    bool getChargeQcEnable() override
    {
        return quick;
    }
    bool getUsb5vEnable() override
    {
        return usb;
    }
    bool getExt5vEnable() override
    {
        return ext;
    }
    bool getExtPort1PowerEnable() override
    {
        return port;
    }
    bool getExtAntennaEnable() override
    {
        return antenna;
    }
    void setChargeEnable(bool value) override
    {
        writes += 'C';
        charge = value;
    }
    void setChargeQcEnable(bool value) override
    {
        writes += 'Q';
        quick = value;
    }
    void setUsb5vEnable(bool value) override
    {
        writes += 'U';
        usb = value;
    }
    void setExt5vEnable(bool value) override
    {
        writes += 'E';
        if (!deny) ext = value;
    }
    void setExtPort1PowerEnable(bool value) override
    {
        writes += 'P';
        port = value;
    }
    void setExtAntennaEnable(bool value) override
    {
        writes += 'A';
        antenna = value;
    }
    void setDisplayBrightness(uint8_t) override
    {
        writes += 'B';
    }
    bool usbCDetect() override
    {
        return c;
    }
    bool usbADetect() override
    {
        return a;
    }
    bool headPhoneDetect() override
    {
        return jack;
    }
    std::string getDisplayPanelIc() override
    {
        return "ILI9881C";
    }
    int getCpuTemp() override
    {
        return 45;
    }
    uint8_t getDisplayBrightness() override
    {
        return 100;
    }
    uint8_t getSpeakerVolume() override
    {
        return 60;
    }
};

int main(int argc, char** argv)
{
    Board board;
    board.powerMonitorData.busVoltage   = 7.86f;
    board.powerMonitorData.shuntCurrent = -0.48f;
    tab5::HomePresenter home(board);
    TestScreen screen;
    uint32_t now = 0;
    auto advance = [&](unsigned delta) {
        now += delta;
        home.update(now, 1797300516);
        if (!screen.renderer->frame([&](auto& c) { return home.draw(c); })) std::abort();
    };
    auto tap = [&](int16_t x, int16_t y) {
        home.input({hal::Input::Down, now, x, y});
        home.input({hal::Input::Up, now, x, y});
        advance(1);
    };
    auto save = [&](const std::string& name) {
        if (argc != 2) return;
        auto* file = std::fopen((argv[1] + name + ".565").c_str(), "wb");
        if (!file) std::abort();
        std::fwrite(screen.pixels.data(), 2, tab5::screen.Area(), file);
        std::fclose(file);
    };
    advance(0);
    const auto background = screen.pixels;
    tap(331, 177);
    if (board.requests) return 16;
    advance(1400);
    if (board.requests != 1) return 17;
    save("-wifi");
    const auto wifi        = screen.pixels;
    const auto description = screen.region({400, 348, 547, 77});
    if (wifi == background || tones != 1 || !board.writes.empty()) return 1;
    tap(925, 288);
    if (screen.pixels != wifi || tones != 1 || !board.writes.empty()) return 2;
    tap(1239, 536);
    advance(60);
    if (screen.pixels == wifi || screen.pixels == background || !board.writes.empty()) return 14;
    tap(331, 177);
    advance(1000);
    if (screen.pixels != wifi || tones != 2 || !board.writes.empty()) return 15;
    tap(257, 170);
    advance(1200);
    save("-antenna");
    if (board.writes != "A" || !board.antenna || screen.region({400, 348, 547, 77}) == description) return 3;
    tap(257, 170);
    if (board.writes != "AA" || board.antenna || screen.region({400, 348, 547, 77}) != description) return 4;
    tap(943, 152);
    advance(1400);
    advance(2000);
    advance(1400);
    if (screen.pixels != background || board.requests != 1) return 5;

    constexpr int x = TAB5_BOARD_TAB5X;
    tap(925, 287 + x);
    tap(925, 179 + 2 * x);
    tap(438, 333 + 2 * x);
    tap(533, 424 + x);
    if (board.writes != "AACQUE" || board.charge || !board.quick || board.usb || board.ext) return 6;
    const auto extOff = screen.region({488, 400, 90, 46});
    board.deny        = true;
    tap(533, 424 + x);
    if (board.ext || extOff != screen.region({488, 400, 90, 46})) return 7;
    tap(94, 510);
    tap(145, 510);
    if (board.port != bool(x) || board.writes != (x ? "AACQUEEP" : "AACQUEE") || tones != 9 + x) return 8;

    const Rect plugs{0, 150, 28, 390};
    const auto empty = screen.region(plugs);
    board.c          = true;
    advance(200);
    const auto usbC = screen.region(plugs);
    if (usbC == empty || !melody.empty()) return 9;
    board.a = true;
    advance(199);
    if (screen.region(plugs) != usbC || !melody.empty()) return 10;
    advance(1);
    const auto usbBoth = screen.region(plugs);
    if (usbBoth == usbC || melody != std::vector<int>{84, 88}) return 11;
    board.jack = true;
    advance(200);
    if (screen.region(plugs) == usbBoth || melody != std::vector<int>{84, 88, 84, 88}) return 12;
    board.a = board.c = board.jack = false;
    advance(200);
    if (screen.region(plugs) != empty || melody != std::vector<int>{84, 88, 84, 88, 88, 84, 88, 84}) return 13;

    // Cancelling the first opening must not start the radio. The antenna opens the same card.
    Board fresh;
    tab5::HomePresenter lazy(fresh);
    auto press = [&](int16_t x, int16_t y) {
        lazy.input({hal::Input::Down, now, x, y});
        lazy.input({hal::Input::Up, now, x, y});
    };
    auto tick = [&](unsigned ms) { lazy.update(now += ms, 1797300516); };
    tick(0);
    press(331, 177);
    tick(80);
    press(20, 20);
    tick(1200);
    if (fresh.requests) return 18;
    fresh.deny = true;
    press(257, 170);
    tick(1200);
    tick(2000);
    if (fresh.requests != 1 || !fresh.antenna) return 19;
    press(20, 20);
    tick(1200);
    fresh.deny = false;
    press(331, 177);
    tick(1200);
    return fresh.requests == 2 ? 0 : 20;
}
