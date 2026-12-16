#include <hal/hal_desktop.h>
#include <sdl_display.h>
#include <app.h>
#include <audio/tones.h>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <memory>

class ClockedDesktop final : public HalDesktop {
public:
    std::vector<int16_t> samples;
    void audioPlay(std::vector<int16_t>& data, bool async) override
    {
        samples = data;
        HalDesktop::audioPlay(data, async);
    }
    bool camera = false;
    void startCameraCapture() override
    {
        camera = true;
    }
    void stopCameraCapture() override
    {
        camera = false;
    }
    bool isCameraCapturing() override
    {
        return camera;
    }
    uint32_t tick = 0xfffffff0u;
    uint32_t millis() override
    {
        return tick;
    }
};

static int exercise()
{
    SdlDisplay display;
    if (!display.open()) return 1;
    auto renderer = std::make_unique<tab5::Renderer>(display, display.surface());
    auto host     = std::make_unique<ClockedDesktop>();
    auto& board   = *host;
    hal::Inject(std::move(host));
    tab5::App app(board, display, *renderer);
    for (int step = 0; step < 150 && !app.runningHome(); ++step) {
        if (!app.update()) return 2;
        board.tick += 40;
    }
    if (!app.runningHome() || board.getSpeakerVolume() != 60) return 3;
    const auto original = std::time(nullptr);
    const auto tomorrow = original + 86400;
    board.setRtcTime(*std::localtime(&tomorrow));
    if (std::abs(board.wallTime() - tomorrow) > 2 || std::abs(std::time(nullptr) - original) > 2) return 11;
    board.startDualMicRecordTest();
    board.startPlayMusicTest();
    board.uartMonitorSend("Hello M5Stack!");
    if (!board.uartMonitorRead().empty() || board.getDualMicRecordTestState() != board.MIC_TEST_RECORDING) return 4;
    board.tick += 1000;
    board.startHeadphoneMicRecordTest();
    board.startPlayMusicTest();
    board.uartMonitorSend("Hello M5Stack!");
    if (board.uartMonitorRead().empty() || board.getMusicPlayTestState() != board.MUSIC_PLAY_PLAYING) return 5;
    board.tick += 2000;
    if (board.getDualMicRecordTestState() != board.MIC_TEST_PLAYING) return 6;
    board.tick += 2000;
    if (board.getMusicPlayTestState() != board.MUSIC_PLAY_IDLE) return 7;
    board.tick += 1000;
    if (board.getHeadphoneMicRecordTestState() != board.MIC_TEST_IDLE) return 8;
    const auto received = board.uartMonitorRead();
    if (std::count(received.begin(), received.end(), '\n') != 5) return 9;
    board.startHeadphoneMicRecordTest();
    board.startPlayMusicTest();
    board.uartMonitorSend("Hello M5Stack!");
    audio::play_tone_from_midi(88);
    if (!SDL_WasInit(SDL_INIT_AUDIO)) return 10;
    // MIDI 88 uses the integer 1318 Hz tone, with a 200-sample fade.
    if (board.samples.size() != 4800 * 2) return 16;
    for (int i = 0; i < 4800; ++i) {
        const double fade   = std::min(1.0, (4800 - i) / 200.0);
        const auto expected = int16_t(32767.0 / 5 * fade * std::sin(2 * std::numbers::pi * 1318 * i / 48000));
        if (board.samples[i * 2] != board.samples[i * 2 + 1] || std::abs(board.samples[i * 2] - expected) > 2)
            return 17;
    }
    // Interrupt an active peripheral through the same SDL close path as the application.
    for (auto type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
        SDL_Event click{};
        click.type          = type;
        click.button.button = SDL_BUTTON_LEFT;
        click.button.x      = 1238;
        click.button.y      = 370;
        SDL_PushEvent(&click);
    }
    for (int i = 0; i < 40 && !board.camera; i++) {
        board.tick += 40;
        if (!app.update()) return 13;
    }
    if (!board.camera) return 14;
    SDL_Event event{};
    event.type = SDL_QUIT;
    SDL_PushEvent(&event);
    return app.update() ? 11 : 0;
}

int main()
{
    for (int i = 0; i < 2; ++i) {
        const auto result = exercise();
        if (!result && static_cast<ClockedDesktop*>(GetHAL())->camera) return 15;
        hal::Destroy();
        if (result) return result;
        if (hal::Check() || SDL_WasInit(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) return 12;
    }
}
