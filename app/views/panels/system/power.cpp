#include <views/panels/panel.h>

namespace tab5 {

namespace {

using namespace mcui::render;

struct Dialog {
    PopupStyle style;
    uint32_t confirm;
    const char* message;
    void (hal::HalBase::*command)();
};

constexpr Dialog _dialogs[] = {{{centered(562, -319, 146, 70), centered(123, -200, 703, 291), 0xb14948, 0x783a39},
                                0xe65a57,
                                "",
                                &hal::HalBase::powerOff},
                               {{centered(562, -245, 146, 70), centered(123, -200, 703, 291), 0x6b6d48, 0x54553d},
                                0x979a60,
                                "Touch the screen to wake it up.",
                                &hal::HalBase::sleepAndTouchWakeup},
                               {{centered(562, -172, 146, 70), centered(123, -163, 703, 291), 0xb18f6c, 0x896b4d},
                                0xd5aa7e,
                                "Please place it still before confirming.",
                                &hal::HalBase::sleepAndShakeWakeup},
                               {{centered(562, -98, 146, 70), centered(123, -116, 703, 291), 0x637991, 0x435a73},
                                0x709dce,
                                "It will automatically wake up in 10 seconds.",
                                &hal::HalBase::sleepAndRtcWakeup}};

class PowerWindow final : public Panel {
public:
    PowerWindow(hal::HalBase& devices, Notices& notices, uint32_t now, PowerAction action, const Dialog& dialog)
        : Panel(devices, notices, dialog.style, now, nullptr, action != PowerAction::Alarm),
          _action(action),
          _dialog(dialog),
          _start_time(now)
    {
    }

private:
    PowerAction _action;
    const Dialog& _dialog;
    uint32_t _start_time;
    int _remaining = 15;

    int center_y() const
    {
        return _dialog.style.target.y + 145;
    }

    Rect button(bool confirm) const
    {
        return centered(confirm ? 330 : 99, center_y() - 360 + 78, 183, 58);
    }

    void confirm(uint32_t now)
    {
        (_devices.*_dialog.command)();
        // Desktop commands and touch sleep return. Stop consuming the countdown immediately.
        close(now);
    }

    void onClick(const hal::Input& event) override
    {
        if (inside(button(false), _press_start) && inside(button(false), event)) {
            close(event.time_ms);
        } else if (inside(button(true), _press_start) && inside(button(true), event)) {
            confirm(event.time_ms);
        }
    }

    bool onUpdate(uint32_t now) override
    {
        if (_action != PowerAction::Off) {
            return false;
        }
        const int seconds = 15 - int((now - _start_time) / 1000);
        if (_remaining == seconds) {
            return false;
        }
        _remaining = seconds;
        if (seconds < 0) {
            confirm(now);
        }
        return true;
    }

    void onOpen(uint32_t now, std::time_t) override
    {
        onUpdate(now);
    }

    bool onDraw(Canvas& canvas) const override
    {
        const bool off   = _action == PowerAction::Off;
        const bool shake = _action == PowerAction::Shake;
        bool ok =
            label(canvas, 210, 462, center_y() - 92,
                  _action == PowerAction::Touch ? "Your device will enter sleepmode." : "Your device will shut down.",
                  Montserrat36, 0xffffff, Align::Left);
        ok &= label(canvas, 211, 462, center_y() - (shake ? 37 : 21),
                    off ? "Shut down automatically in " + std::to_string(_remaining) + " seconds." : _dialog.message,
                    Montserrat24, 0xffffff, Align::Left);
        if (shake) {
            ok &= label(canvas, 212, 462, center_y() - 6, "Shake the device to wake it up.", Montserrat24, 0xffffff,
                        Align::Left);
        }
        ok &= canvas.RoundRect(213, button(false), 18, Color::FromHex(_dialog.style.border));
        ok &= canvas.RoundRect(214, button(true), 18, Color::FromHex(_dialog.confirm));
        ok &= label(canvas, 215, 739, center_y() + 78, "Cancel", Montserrat24, 0xffffff);
        ok &= label(canvas, 216, 970, center_y() + 78, off ? "Shut Down" : "Sleep", Montserrat24, 0xffffff);
        return ok;
    }
};

}  // namespace

PanelPtr powerPanel(hal::HalBase& devices, Notices& notices, uint32_t now, PowerAction action)
{
    return std::make_unique<PowerWindow>(devices, notices, now, action, _dialogs[static_cast<unsigned>(action)]);
}

}  // namespace tab5
