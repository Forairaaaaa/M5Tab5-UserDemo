#include <ui/home.h>
#include <apps/utils/audio/audio.h>
#include <sdl_display.h>
#include <memory>
#include <cstdio>

static std::vector<int> tones;
void audio::play_tone_from_midi(int midi, double)
{
    tones.push_back(midi);
}

struct Devices final : hal::Devices {
    uint8_t light = 100, volume = 60;
    int writes = 0, audio_writes = 0, samples = 0;
    bool limit     = false;
    std::string ic = "ILI9881C";
    uint8_t getDisplayBrightness() override
    {
        return light;
    }
    void setDisplayBrightness(uint8_t target) override
    {
        ++writes;
        light = limit ? 75 : target;
    }
    std::string getDisplayPanelIc() override
    {
        return ic;
    }
    uint8_t getSpeakerVolume() override
    {
        return volume;
    }
    void setSpeakerVolume(uint8_t target) override
    {
        ++audio_writes;
        volume = target;
    }
    int getCpuTemp() override
    {
        return 45;
    }
    void updatePowerMonitorData() override
    {
        ++samples;
    }
    bool getChargeEnable() override
    {
        return true;
    }
    bool getUsb5vEnable() override
    {
        return true;
    }
    bool getExt5vEnable() override
    {
        return true;
    }
};

static void pointer(uint32_t type, int x, int y)
{
    SDL_Event e{};
    e.type = type;
    if (type == SDL_MOUSEMOTION) {
        e.motion.state = SDL_BUTTON_LMASK;
        e.motion.x     = x;
        e.motion.y     = y;
    } else if (type == SDL_WINDOWEVENT) {
        e.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    } else if (type == SDL_MOUSEBUTTONDOWN || type == SDL_MOUSEBUTTONUP) {
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x      = x;
        e.button.y      = y;
    }
    if (SDL_PushEvent(&e) < 0) std::abort();
}

static int exercise(const char* path)
{
    SdlDisplay display;
    if (!display.open()) return 1;
    auto renderer = std::make_unique<ui::Renderer>(display, display.surface());
    Devices devices;
    devices.powerMonitorData.busVoltage   = 7.86f;
    devices.powerMonitorData.shuntCurrent = -0.48f;
    ui::Home home(devices);
    auto draw = [&] { return renderer->frame([&](auto& canvas) { return home.draw(canvas); }); };
    auto pump = [&]() {
        hal::Input event{};
        while (display.poll(event)) {
            if (event.kind == hal::Input::Quit) return false;
            if (event.kind == hal::Input::Expose) renderer->invalidate();
            home.input(event);
        }
        return true;
    };
    auto click = [&](int x, int y) {
        pointer(SDL_MOUSEBUTTONDOWN, x, y);
        pointer(SDL_MOUSEBUTTONUP, x, y);
        return pump() && draw();
    };
    auto save = [&](const std::string& suffix) {
        if (!path) return;
        auto* file = std::fopen((path + suffix + ".565").c_str(), "wb");
        if (!file) std::abort();
        std::fwrite(display.surface().pixels, 2, ui::screen.Area(), file);
        std::fclose(file);
    };
    constexpr std::time_t wall = 1797300516;
    if (!home.update(0, wall) || !draw() || !pump()) return 2;
    save("-home");
    if (home.update(99, wall) || !home.update(100, wall) || devices.samples != 2) return 3;
    if (!click(1105, 494) || devices.writes != 0 || tones != std::vector<int>{96}) return 4;
    for (int i = 0; i < 5; ++i)
        if (!click(1279, 578)) return 5;
    if (devices.light != 20 || devices.writes != 4 || tones.back() != 76) return 6;
    pointer(SDL_MOUSEBUTTONUP, 1145, 536);
    pointer(SDL_MOUSEBUTTONDOWN, 1145, 536);
    pointer(SDL_MOUSEMOTION, 1239, 536);
    pointer(SDL_MOUSEBUTTONUP, 1145, 536);
    pointer(SDL_MOUSEBUTTONDOWN, 1145, 536);
    pointer(SDL_WINDOWEVENT, 0, 0);
    pointer(SDL_MOUSEBUTTONUP, 1145, 536);
    if (!pump() || !click(1186, 536) || devices.writes != 4) return 7;
    for (int i = 0; i < 5; ++i)
        if (!click(1145, 536)) return 8;
    if (devices.light != 100 || devices.writes != 8) return 9;
    for (int i = 0; i < 3; ++i)
        if (!click(1145, 674)) return 10;
    if (devices.volume != 100 || devices.audio_writes != 2) return 11;
    home.update(SDL_GetTicks() + 1000, wall);
    if (!draw()) return 12;
    save("-max");
    for (int i = 0; i < 6; ++i)
        if (!click(1239, 674)) return 13;
    if (devices.volume || devices.audio_writes != 7) return 14;
    devices.limit = true;
    if (!click(1239, 536) || devices.light != 75 || devices.writes != 9) return 15;
    home.update(SDL_GetTicks() + 2000, wall);
    if (!draw()) return 16;
    const auto actual = display.surface();
    const std::vector<uint16_t> pixels(actual.pixels, actual.pixels + ui::screen.Area());
    ui::Home readback(devices);
    readback.update(0, wall);
    renderer->invalidate();
    if (!renderer->frame([&](auto& canvas) { return readback.draw(canvas); }) ||
        !std::equal(pixels.begin(), pixels.end(), actual.pixels))
        return 17;
    for (const char* ic : {"ST7121", "ST7123"}) {
        devices.ic = ic;
        ui::Home alternate(devices);
        alternate.update(0, wall);
        if (!renderer->frame([&](auto& canvas) { return alternate.draw(canvas); })) return 18;
    }
    pointer(SDL_QUIT, 0, 0);
    return pump() ? 19 : 0;
}

int main(int argc, char** argv)
{
    int status = exercise(argc == 2 ? argv[1] : nullptr);
    if (status) std::fprintf(stderr, "Home replay failed at step %d\n", status);
    return status ? status : (SDL_WasInit(SDL_INIT_VIDEO) ? 20 : 0);
}
