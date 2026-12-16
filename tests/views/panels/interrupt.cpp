#include "panel_test.h"

using hal::Input;

struct Board : PanelBoard {
    int ports = 0, releases = 0, scans = 0;
    int gains = 0, captures = 0, stops = 0;
    int pins = 0, toggles = 0, cameras = 0;
    int dimmed = 0;

    void initPortAI2c() override
    {
        ++ports;
    }
    void deinitPortAI2c() override
    {
        ++releases;
    }
    std::vector<uint8_t> i2cScan(bool) override
    {
        ++scans;
        return {};
    }
    void setMicrophoneGain(float) override
    {
        ++gains;
    }
    void audioRecord(std::vector<int16_t>&, uint16_t, float) override
    {
        ++captures;
    }
    void stopPlayMusicTest() override
    {
        ++stops;
    }
    void gpioInitOutput(uint8_t) override
    {
        ++pins;
    }
    void gpioSetLevel(uint8_t, bool high) override
    {
        toggles += high;
    }
    void startCameraCapture() override
    {
        ++cameras;
    }
    void setDisplayBrightness(uint8_t) override
    {
        ++dimmed;
    }
};

int main(int, char** argv)
{
    Board b;
    Replay r(b, argv);
    constexpr int x = TAB5_BOARD_TAB5X ? 42 : 135, y = TAB5_BOARD_TAB5X ? 540 : 589;
    const auto home = r.pixels;
    r.tap(x, y);
    r.advance(60);
    r.tap(1239, 536);
    r.advance(30);
    r.tap(865, 639);
    r.advance(70);
    r.tap(1239, 536);
    r.tap(1238, 370);
    r.advance(40);
    // This point is outside the moving window but inside its eventual bounds.
    r.event(Input::Down, 495, 275);
    r.advance(350);
    r.event(Input::Up, 495, 275);
    r.advance(600);
    if (b.ports || b.releases || b.scans || b.gains || b.captures || b.stops || b.cameras || b.dimmed ||
        r.pixels != home)
        return 1;

    r.tap(x, y);
    r.advance(1000);
    r.tap(1239, 536);
    if (b.ports != 1 || b.releases != 1 || b.scans != 1 || b.dimmed) return 2;
    r.tap(1239, 536);
    if (b.dimmed != 1 || b.releases != 1) return 3;

    // The RS485 button is still displaced to the right at 210 ms.
    r.tap(1137, 365);
    r.advance(209);
    r.event(Input::Down, 1010, 535);
    r.advance(25);
    r.event(Input::Up, 1010, 535);
    r.event(Input::Up, 1010, 535);
    if (b.uartMonitorData.txQueue.size() != std::string("Hello M5Stack!\n").size()) return 4;
    r.tap(10, 10);
    r.advance(45);
    r.tap(1053, 245);
    r.advance(209);
    // MBUS and Ext.Port1 share a clock but have different origins on this frame.
    r.tap(1023, 146);
    if (b.pins != 24 || b.toggles != 1) return 5;
    r.tap(10, 10);
    r.advance(50);
    r.tap(1053, 245);
    r.advance(1000);
    if (b.pins != 48 || b.toggles != 1) return 6;
    r.dismiss();

    r.tap(331, 173);
    r.advance(50);
    r.tap(1239, 536);
    r.advance(40);
    r.tap(1239, 536);
    if (b.dimmed != 2) return 7;
}
