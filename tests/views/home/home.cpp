#include <views/home/presenter.h>
#include <graphics/theme.h>
#include <algorithm>
#include <audio/tones.h>
#include <sdl_display.h>
#include <memory>
#include <cstdio>

static std::vector<int> tones;
void audio::play_next_tone_progression(double)
{
}
void audio::play_random_tone(int, double)
{
}
void audio::play_melody(const std::vector<int>&, double)
{
}
void audio::play_tone_from_midi(int midi, double)
{
    tones.push_back(midi);
}

struct Devices final : hal::HalBase {
    uint8_t light = 100, volume = 60;
    int writes = 0, audio_writes = 0, samples = 0;
    int temperature = 45, temperature_reads = 0, imu_reads = 0;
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
        ++temperature_reads;
        return temperature;
    }
    void updateImuData() override
    {
        ++imu_reads;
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

static bool instruments(tab5::Renderer& renderer, const tab5::render::Surface& screen)
{
    using namespace tab5::render;
    Devices board;
    board.volume                        = 100;
    board.powerMonitorData.shuntCurrent = -0.48f;
    board.powerMonitorData.busVoltage   = 7.86f;
    std::tm end{};
    end.tm_year = 126;
    end.tm_mon  = 11;
    end.tm_mday = 31;
    end.tm_hour = 23;
    end.tm_min = end.tm_sec = 59;
    const auto wall         = std::mktime(&end);
    const auto capture      = [&](Rect rect) {
        std::vector<uint16_t> result;
        for (int y = rect.y; y < rect.Bottom(); ++y) {
            auto* start = screen.RowPtr(y) + rect.x;
            result.insert(result.end(), start, start + rect.width);
        }
        return result;
    };
    const Rect light{1195, 446, 85, 43}, volume{1216, 589, 64, 36}, ic{1105, 424, 175, 20};
    const Rect clock{912, 99, 130, 25}, date{912, 126, 130, 25}, temperature{598, 430, 32, 24};
    const Rect arrow{916, 69, 22, 23}, voltage{749, 12, 91, 27}, current{749, 44, 91, 27};
    const auto draw = [&](tab5::HomePresenter& page) { return renderer.frame([&](auto& c) { return page.draw(c); }); };
    std::vector<uint16_t> lastIc, fullLight, fullVolume;
    for (const char* model : {"ILI9881C", "ST7121", "ST7123"}) {
        board.ic = model;
        tab5::HomePresenter page(board);
        if (!page.update(0, wall) || !draw(page) || capture(ic) == lastIc) return false;
        lastIc = capture(ic);
        if (!fullLight.empty() && (capture(light) != fullLight || capture(volume) != fullVolume)) return false;
        fullLight        = capture(light);
        fullVolume       = capture(volume);
        const auto white = Color::FromHex(0xfefefe).ToRgb565();
        if (std::count(fullLight.begin(), fullLight.end(), white) < 100 ||
            std::count(fullVolume.begin(), fullVolume.end(), white) < 50)
            return false;
    }
    board.samples = board.temperature_reads = board.imu_reads = 0;
    tab5::HomePresenter page(board);
    const uint32_t begin = 0xffffff00U;
    auto step            = [&](uint32_t ms) { return page.update(begin + ms, wall + ms / 1000) && draw(page); };
    if (!page.update(begin, wall) || !draw(page)) return false;
    const auto timeBefore = capture(clock), dateBefore = capture(date), tempBefore = capture(temperature);
    const auto arrowBefore = capture(arrow), voltBefore = capture(voltage), ampBefore = capture(current);
    board.temperature                   = 51;
    board.powerMonitorData.shuntCurrent = 0;
    board.powerMonitorData.busVoltage   = 8.20f;
    board.imuData.accelX                = 1.f;
    board.imuData.accelY                = -1.f;
    board.imuData.gyroZ                 = 2.f;
    if (page.update(begin + 99, wall) || board.samples != 1 || board.imu_reads != 1) return false;
    if (!step(100) || board.samples != 2 || board.imu_reads != 2 || capture(arrow) == arrowBefore ||
        capture(voltage) == voltBefore || capture(current) == ampBefore)
        return false;
    if (!step(400)) return false;
    const auto pink = Color::FromHex(0xff589d).ToRgb565();
    const auto dot  = capture({1032, 479 + TAB5_BOARD_TAB5X, 58, 58});
    if (std::count(dot.begin(), dot.end(), pink) < 2300 || screen.RowPtr(558)[1011] == pink) return false;
    board.powerMonitorData.shuntCurrent = -0.48f;
    if (!step(999) || capture(arrow) != arrowBefore || capture(clock) != timeBefore || capture(date) != dateBefore ||
        capture(temperature) != tempBefore || board.temperature_reads != 1)
        return false;
    return step(1000) && capture(clock) == timeBefore && capture(date) != dateBefore && step(1060) &&
           capture(clock) != timeBefore && capture(temperature) != tempBefore && board.temperature_reads == 2 &&
           board.samples == 4 && board.imu_reads == 4;
}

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
    auto renderer = std::make_unique<tab5::Renderer>(display, display.surface());
    Devices devices;
    devices.powerMonitorData.busVoltage   = 7.86f;
    devices.powerMonitorData.shuntCurrent = -0.48f;
    tab5::HomePresenter home(devices);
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
        std::fwrite(display.surface().pixels, 2, tab5::screen.Area(), file);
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
    const std::vector<uint16_t> pixels(actual.pixels, actual.pixels + tab5::screen.Area());
    tab5::HomePresenter readback(devices);
    readback.update(0, wall);
    renderer->invalidate();
    if (!renderer->frame([&](auto& canvas) { return readback.draw(canvas); }) ||
        !std::equal(pixels.begin(), pixels.end(), actual.pixels))
        return 17;
    for (const char* ic : {"ST7121", "ST7123"}) {
        devices.ic = ic;
        tab5::HomePresenter alternate(devices);
        alternate.update(0, wall);
        if (!renderer->frame([&](auto& canvas) { return alternate.draw(canvas); })) return 18;
    }
    if (!instruments(*renderer, display.surface())) return 21;
    pointer(SDL_QUIT, 0, 0);
    return pump() ? 19 : 0;
}

int main(int argc, char** argv)
{
    int status = exercise(argc == 2 ? argv[1] : nullptr);
    if (status) std::fprintf(stderr, "Home replay failed at step %d\n", status);
    return status ? status : (SDL_WasInit(SDL_INIT_VIDEO) ? 20 : 0);
}
