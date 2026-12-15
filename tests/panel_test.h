#pragma once
#include <ui/home.h>
#include <ui/renderer.h>
#include <apps/utils/audio/audio.h>
#include <cstdio>
#include <cstdlib>

static int progressions;
static std::vector<int> tones;
void audio::play_tone_from_midi(int note, double)
{
    tones.push_back(note);
}
void audio::play_random_tone(int, double)
{
}
void audio::play_next_tone_progression(double)
{
    ++progressions;
}
void audio::play_melody(const std::vector<int>&, double)
{
}

struct PanelBoard : hal::HalBase {
    PanelBoard()
    {
        powerMonitorData.busVoltage   = 7.86f;
        powerMonitorData.shuntCurrent = -0.48f;
    }
    bool getExt5vEnable() override
    {
        return true;
    }
    bool getChargeEnable() override
    {
        return true;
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
    std::string getDisplayPanelIc() override
    {
        return "ILI9881C";
    }
};

struct Replay final : ui::Display {
    using Rect                   = mcui::render::Rect;
    using Surface                = mcui::render::Surface;
    std::vector<uint16_t> pixels = std::vector<uint16_t>(ui::screen.Area());
    std::unique_ptr<ui::Renderer> renderer;
    ui::Home home;
    uint32_t now     = 0;
    std::time_t wall = 1797300516;
    const char* prefix;
    Replay(hal::HalBase& board, char** argv) : home(board), prefix(argv[1])
    {
        auto surface = Surface::FromBytes(pixels.data(), 1280, 720, 2560, mcui::render::PixelFormat::kRgb565);
        renderer     = std::make_unique<ui::Renderer>(*this, surface);
        advance(0);
    }
    void Present(const Rect&, const Surface&) override
    {
    }
    bool presented() const override
    {
        return true;
    }
    void advance(unsigned ms)
    {
        now += ms;
        home.update(now, wall);
        if (!renderer->frame([&](auto& c) { return home.draw(c); })) std::abort();
    }
    void event(hal::Input::Kind kind, int x, int y)
    {
        home.input({kind, now, int16_t(x), int16_t(y)});
    }
    void tap(int x, int y)
    {
        event(hal::Input::Down, x, y);
        event(hal::Input::Up, x, y);
        advance(1);
    }
    void swipe(int x, int y, int end)
    {
        event(hal::Input::Down, x, y);
        event(hal::Input::Move, x, end);
        event(hal::Input::Up, x, end);
        advance(1);
    }
    void open(int x, int y)
    {
        tap(x, y);
        for (int i = 0; i < 35; i++) advance(40);
    }
    void dismiss(int x = 10, int y = 12)
    {
        tap(x, y);
        advance(801);
    }
    void save(std::string name)
    {
        auto partial = pixels;
        renderer->invalidate();
        advance(0);
        if (partial != pixels) std::abort();
        if (!prefix) return;
        auto* f = std::fopen((prefix + ("-" + name + ".565")).c_str(), "wb");
        if (!f || std::fwrite(pixels.data(), 2, pixels.size(), f) != pixels.size() || std::fclose(f)) std::abort();
    }
};
