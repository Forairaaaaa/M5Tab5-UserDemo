#include <app.h>
#include <input/pointer.h>
#include <algorithm>
#include <vector>
#include <assets/images.h>
#include <sdl_display.h>
#include <hal/hal_desktop.h>
#include <cmath>
#include <cstdio>
#include <cstring>

struct Board final : hal::HalBase {
    uint32_t now   = 0;
    uint8_t volume = 40, light = 100;
    std::string events;
    uint32_t millis() override
    {
        return now;
    }
    // The cursor round trip below compares every pixel, including the RTC seconds.
    std::time_t wallTime() override
    {
        return 1735689600;
    }
    void setSpeakerVolume(uint8_t level) override
    {
        volume = level;
        events += std::to_string(level) + " ";
    }
    void playStartupSfx() override
    {
        events += "sfx ";
    }
    bool startWifiAp() override
    {
        events += "ap ";
        return true;
    }
    uint8_t getSpeakerVolume() override
    {
        return volume;
    }
    void setDisplayBrightness(uint8_t value) override
    {
        light = value;
    }
    uint8_t getDisplayBrightness() override
    {
        return light;
    }
    bool getChargeEnable() override
    {
        return true;
    }
    bool getExt5vEnable() override
    {
        return true;
    }
    bool getUsb5vEnable() override
    {
        return true;
    }
    int getCpuTemp() override
    {
        return 45;
    }
    void updatePowerMonitorData() override
    {
        powerMonitorData.busVoltage   = 7.86f;
        powerMonitorData.shuntCurrent = -0.48f;
    }
};

static void quit()
{
    SDL_Event e{};
    e.type = SDL_QUIT;
    SDL_PushEvent(&e);
}

static int exercise(bool preview, const char* output, tab5::BootView::Transition transition)
{
    SdlDisplay display;
    if (!display.open()) return 1;
    auto renderer = std::make_unique<tab5::Renderer>(display, display.surface());
    if (preview) {
        hal::Inject(std::make_unique<HalDesktop>());
        tab5::App app(*GetHAL(), display, *renderer);
        while (app.update()) SDL_Delay(4);
        return 0;
    }
    auto simulated = std::make_unique<Board>();
    auto& board    = *simulated;
    hal::Inject(std::move(simulated));
    {
        tab5::App early(board, display, *renderer);
        if (!early.update()) return 2;
        quit();
        if (early.update() || !board.events.empty()) return 3;
    }

    {
        // A long pause can skip the entire fade. Play the sound once and keep the original deadline.
        Board delayed;
        tab5::App app(delayed, display, *renderer);
        for (uint32_t ms : {0u, 120u, 2100u, 2100u}) {
            delayed.now = ms;
            if (!app.update() || app.runningHome()) return 19;
        }
        if (delayed.events != "sfx ") return 20;
        delayed.now = 3459;
        if (!app.update() || app.runningHome() || delayed.events != "sfx ") return 21;
        ++delayed.now;
        if (!app.update() || !app.runningHome() || delayed.events != "sfx ") return 22;
    }

    {
        Board muted;
        muted.volume = 0;
        muted.light  = 20;
        tab5::App app(muted, display, *renderer, transition);
        for (uint32_t ms : {0u, 20u, 550u, 1000u, 2950u, 3500u}) {
            muted.now = ms;
            if (!app.update() || !muted.events.empty() || muted.volume || muted.light != 20) return 36;
        }
        if (!app.runningHome()) return 37;
    }

    struct Replay final : hal::InputSource {
        explicit Replay(SdlDisplay& sdl) : sdl(sdl)
        {
        }
        bool poll(hal::Input& event) override
        {
            return pointer.poll(event) || sdl.poll(event);
        }
        SdlDisplay& sdl;
        tab5::PointerInput pointer;
    } replay(display);
    tab5::App app(board, replay, *renderer, transition);
    std::vector<uint16_t> landing;
    const uint32_t enter = transition == tab5::BootView::BakedWindow ? 1600 : 3010;
    std::vector<uint16_t> settled;
    for (uint32_t ms = 0; ms < 6000; ms += 10) {
        board.now = 0xffffff00u + ms;
        if (ms == 120 || ms == 700 || ms == 1200 || ms == enter - 50 || ms == enter + 270) {
            // An expose during boot must redraw without repeating startup commands.
            SDL_Event expose{};
            expose.type         = SDL_WINDOWEVENT;
            expose.window.event = SDL_WINDOWEVENT_EXPOSED;
            SDL_PushEvent(&expose);
            replay.pointer.touch(board.now, true, 536, 40);
            replay.pointer.touch(board.now, false);
        }
        if (!app.update() || board.light != 100) return 4;
        if (ms < 550 && (!board.events.empty() || app.runningHome())) return 5;
        if (ms >= 550 && ms < enter + 450 && board.events != "sfx ") return 6;
        if (ms == 550 && (!app.update() || board.events != "sfx ")) return 35;
        const auto surface = display.surface();
        auto colored       = [&](int x, int y, int w, int h) {
            for (int row = y; row < y + h; ++row)
                for (int col = x; col < x + w; ++col)
                    if (surface.pixels[row * surface.stride_px + col] != 0xffff) return true;
            return false;
        };
        if (ms == 200 && colored(0, 0, 1280, 720)) return 27;
        if (ms == 550 && colored(430, 290, 410, 130)) return 28;
        if (ms == 600 && !colored(1160, 650, 120, 70)) return 29;
        // Track the blue 5 / 5X as part of the same plane as TAB. It must
        // already be present in the small pose and never enter from the right.
        if (ms == 610 || ms == 700 || ms == 850) {
            int blue = -1;
            for (int y = 300; y < 415; ++y) {
                for (int x = 430; x < 1280; ++x) {
                    const auto pixel = surface.pixels[y * surface.stride_px + x];
                    if ((pixel & 31) - (pixel >> 11) > 4) blue = std::max(blue, x);
                }
            }
            if (ms == 610 && (blue < 510 || blue > 560)) return 30;
            if (ms == 700 && (blue < 640 || blue > 700 || colored(430, 300, 65, 115))) return 31;
            if (ms == 850 && (blue < 730 || blue > 775)) return 32;
        }
        if (ms == 1000) {
            settled.assign(surface.pixels, surface.pixels + tab5::screen.Area());
        }
        if (ms == 1400) {
            if (!colored(697, 300, 85, 115) || colored(790, 300, 490, 115)) return 33;
            if (!std::equal(settled.begin(), settled.end(), surface.pixels)) return 34;
            if (output) {
                auto* file = std::fopen(output, "wb");
                if (!file) return 7;
                std::fwrite(surface.pixels, 2, tab5::screen.Area(), file);
                std::fclose(file);
            }
        }
        if (ms == enter + 40) {
            // The departing wordmark and the incoming home must be visible at the same time.
            if (!colored(490, 300, 300, 115) || !colored(0, 300, 64, 115)) return 26;
        }
        if (ms == enter + 140) {
            // The left edge has entered. The right side is still white.
            if (!colored(90, 220, 200, 200) || colored(1020, 20, 240, 680) || app.runningHome()) return 23;
        }
        if (ms == enter + 430) {
            if (app.runningHome() || board.volume != 40) return 24;
            landing.assign(surface.pixels, surface.pixels + tab5::screen.Area());
        }
        if (app.runningHome()) {
            if (board.events != "sfx " || board.volume != 40 || ms != enter + 450) return 8;
            if (surface.pixels[0] != static_cast<const uint16_t*>(assets::launcher_bg.data)[0]) return 9;
            if (landing.empty() || !std::equal(landing.begin(), landing.end(), surface.pixels)) return 25;
            std::printf("Home %u ms, AP idle\n", ms);
            auto& input = replay.pointer;
            const std::vector<uint16_t> before(surface.pixels, surface.pixels + tab5::screen.Area());
            input.mouse(board.now, 599, 176, true);
            if (!app.update() || std::equal(before.begin(), before.end(), surface.pixels)) return 14;
            input.disconnect(board.now);
            if (!app.update() || board.light != 100 || !std::equal(before.begin(), before.end(), surface.pixels))
                return 15;
            input.touch(board.now, true, 536, 40);
            input.touch(board.now, true, 536, 160);
            input.touch(board.now, false);
            if (!app.update() || board.light != 100) return 16;
            input.mouse(board.now, 0, 0, true);
            input.mouse(board.now, 0, 0, false);
            if (!app.update() || board.light != 80) return 17;
            input.disconnect(board.now);
            input.touch(board.now, true, 536, 134);
            input.touch(board.now, false);
            if (!app.update() || board.light != 100) return 18;
            for (auto type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
                SDL_Event e{};
                e.type          = type;
                e.button.button = SDL_BUTTON_LEFT;
                e.button.x      = 1239;
                e.button.y      = 536;
                SDL_PushEvent(&e);
            }
            if (!app.update() || board.light != 80) return 10;
            board.now += 1500;
            if (!app.update() || board.events != "sfx ") return 11;
            quit();
            return app.update() ? 12 : 0;
        }
    }
    return 13;
}

int main(int argc, char** argv)
{
    const bool preview = argc == 2 && !std::strcmp(argv[1], "--preview");
    int result         = exercise(preview, argc == 2 && !preview ? argv[1] : nullptr, tab5::BootView::Window);
    hal::Destroy();
    if (!result && argc == 1) {
        result = exercise(false, nullptr, tab5::BootView::BakedWindow);
        hal::Destroy();
    }
    if (result) std::fprintf(stderr, "App test failed at step %d\n", result);
    return result;
}
