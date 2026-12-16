#include <views/panels/panel.h>
#include "waveform.h"

namespace tab5 {
namespace {
using namespace mcui::render;
using Board = hal::HalBase;

class Music final : public Panel {
public:
    Music(Board& b, Notices& n, uint32_t now)
        : Panel(b, n, {centered(225, 279, 75, 75), centered(236, 116, 413, 204)}, now, nullptr, false)
    {
        devices_.setMicrophoneGain(20);
    }
    ~Music() override
    {
        stop();
    }

private:
    Wave aec_;
    std::vector<int16_t> samples_;
    uint32_t captured_             = 0;
    Board::MusicPlayState_t state_ = Board::MUSIC_PLAY_IDLE;
    bool released_                 = false;
    void stop()
    {
        if (!released_ && devices_.getMusicPlayTestState() != Board::MUSIC_PLAY_STOPPING) devices_.stopPlayMusicTest();
        released_ = true;
    }
    void closing(uint32_t) override
    {
        stop();
    }
    void opened(uint32_t now, std::time_t) override
    {
        captured_ = now - 20;
        tick(now);
    }
    bool tick(uint32_t now) override
    {
        auto previous = state_;
        state_        = devices_.getMusicPlayTestState();
        if (now - captured_ < 20) return state_ != previous;
        captured_ = now;
        devices_.audioRecord(samples_, 4, 20);
        aec_.append(samples_, 1);
        return true;
    }
    Rect button() const
    {
        const int size = state_ == Board::MUSIC_PLAY_STARTING || state_ == Board::MUSIC_PLAY_STOPPING ? 108 : 88;
        return centered(371, 116, size, size);
    }
    void click(const hal::Input& e) override
    {
        if (!inside(button(), e) || !inside(button(), start_)) return;
        switch (devices_.getMusicPlayTestState()) {
            case Board::MUSIC_PLAY_IDLE:
            case Board::MUSIC_PLAY_ERROR:
                devices_.startPlayMusicTest();
                break;
            case Board::MUSIC_PLAY_STARTING:
            case Board::MUSIC_PLAY_PLAYING:
                devices_.stopPlayMusicTest();
                break;
            case Board::MUSIC_PLAY_STOPPING:
                break;
        }
        state_ = devices_.getMusicPlayTestState();
    }
    bool content(Canvas& c) const override
    {
        bool ok = c.RoundRect(210, {695, 400, 243, 153}, 12, Color::FromHex(0x5a5a5a));
        ok &= aec_.draw(c, 300, 816, 459);
        ok &= label(c, 211, 816, 535, "Speaker Output Capture", Montserrat16, 0xd6d6d6);
        uint32_t color      = 0x31d584;
        const char* message = "PLAY";
        bool idle           = state_ == Board::MUSIC_PLAY_IDLE;
        bool error          = state_ == Board::MUSIC_PLAY_ERROR;
        switch (state_) {
            case Board::MUSIC_PLAY_IDLE:
                break;
            case Board::MUSIC_PLAY_STARTING:
                message = "STARTING";
                break;
            case Board::MUSIC_PLAY_PLAYING:
                message = "STOP";
                break;
            case Board::MUSIC_PLAY_STOPPING:
                message = "STOPPING";
                color   = 0xd5a331;
                break;
            case Board::MUSIC_PLAY_ERROR:
                message = "RETRY";
                color   = 0xd04848;
                break;
        }
        ok &= c.RoundRect(212, button(), button().width / 2, Color::FromHex(color), 6, Color::FromHex(0x383838));
        const auto& font =
            state_ == Board::MUSIC_PLAY_STARTING || state_ == Board::MUSIC_PLAY_STOPPING ? Montserrat16 : Montserrat18;
        ok &= label(c, 213, 1011, idle ? 465 : 476, message, font, error ? 0xffffff : 0x0b4d2c);
        if (idle)
            ok &= label(c, 214, 1011, 487, "MUSIC", Montserrat18, 0x0b4d2c);
        else if (!error)
            ok &= busyRing(c, 215, 1011, 476, button().width / 2 + 1, 4, captured_, color);
        return ok;
    }
};
}  // namespace
PanelPtr musicPanel(hal::HalBase& b, Notices& n, uint32_t now)
{
    return std::make_unique<Music>(b, n, now);
}
}  // namespace tab5
