#include <views/panels/panel.h>
#include "waveform.h"

namespace tab5 {

namespace {

using namespace mcui::render;
using Board = hal::HalBase;

class MusicTestWindow final : public Panel {
public:
    MusicTestWindow(Board& devices, Notices& notices, uint32_t now)
        : Panel(devices, notices, {centered(225, 279, 75, 75), centered(236, 116, 413, 204), Skeleton::Audio}, now,
                nullptr, false)
    {
    }

    ~MusicTestWindow() override
    {
        stop();
    }

private:
    Waveform _aec_waveform;
    std::vector<int16_t> _samples;
    uint32_t _last_capture         = 0;
    Board::MusicPlayState_t _state = Board::MUSIC_PLAY_IDLE;
    bool _active                   = false;

    void stop()
    {
        if (_active && _devices.getMusicPlayTestState() != Board::MUSIC_PLAY_STOPPING) {
            _devices.stopPlayMusicTest();
        }
        _active = false;
    }

    void onClose(uint32_t) override
    {
        stop();
    }

    void onOpen(uint32_t now, std::time_t) override
    {
        _devices.setMicrophoneGain(20);
        _active       = true;
        _last_capture = now - 20;
        onUpdate(now);
    }

    bool onUpdate(uint32_t now) override
    {
        auto previous = _state;
        _state        = _devices.getMusicPlayTestState();
        if (now - _last_capture < 20) {
            return _state != previous;
        }
        _last_capture = now;
        _devices.audioRecord(_samples, 4, 20);
        _aec_waveform.append(_samples, 1);
        return true;
    }

    Rect button() const
    {
        const int size = _state == Board::MUSIC_PLAY_STARTING || _state == Board::MUSIC_PLAY_STOPPING ? 108 : 88;
        return centered(371, 116, size, size);
    }

    void onClick(const hal::Input& event) override
    {
        if (!inside(button(), event) || !inside(button(), _press_start)) {
            return;
        }
        ensureStarted(event.timeMs);
        switch (_devices.getMusicPlayTestState()) {
            case Board::MUSIC_PLAY_IDLE:
            case Board::MUSIC_PLAY_ERROR:
                _devices.startPlayMusicTest();
                break;
            case Board::MUSIC_PLAY_STARTING:
            case Board::MUSIC_PLAY_PLAYING:
                _devices.stopPlayMusicTest();
                break;
            case Board::MUSIC_PLAY_STOPPING:
                break;
        }
        _state = _devices.getMusicPlayTestState();
    }

    bool onDraw(Canvas& canvas) const override
    {
        bool ok = canvas.RoundRect(210, {695, 399, 243, 154}, 12, Color::FromHex(0x5a5a5a));
        ok &= _aec_waveform.draw(canvas, 300, 816, 459);
        ok &= label(canvas, 211, 816, 535, "Speaker Output Capture", Montserrat16, 0xd6d6d6);
        uint32_t color      = 0x31d584;
        const char* message = "PLAY";
        bool idle           = _state == Board::MUSIC_PLAY_IDLE;
        bool error          = _state == Board::MUSIC_PLAY_ERROR;
        switch (_state) {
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
        ok &= canvas.RoundRect(212, button(), button().width / 2, Color::FromHex(color), 6, Color::FromHex(0x383838));
        const auto& font =
            _state == Board::MUSIC_PLAY_STARTING || _state == Board::MUSIC_PLAY_STOPPING ? Montserrat16 : Montserrat18;
        ok &= label(canvas, 213, 1011, idle ? 465 : 476, message, font, error ? 0xffffff : 0x0b4d2c);
        if (idle) {
            ok &= label(canvas, 214, 1011, 487, "MUSIC", Montserrat18, 0x0b4d2c);
        } else if (!error) {
            ok &= draw_busy_ring(canvas, 215, 1011, 476, button().width / 2 + 1, 4, _last_capture, color);
        }
        return ok;
    }
};

}  // namespace

PanelPtr musicPanel(hal::HalBase& devices, Notices& notices, uint32_t now)
{
    return std::make_unique<MusicTestWindow>(devices, notices, now);
}

}  // namespace tab5
