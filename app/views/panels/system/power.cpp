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
constexpr Dialog dialogs[] = {{{centered(562, -319, 146, 70), centered(123, -200, 703, 291), 0xb14948, 0x783a39},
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

class Power final : public Panel {
public:
    Power(hal::HalBase& b, Notices& notices, uint32_t now, PowerAction action, const Dialog& dialog)
        : Panel(b, notices, dialog.style, now, nullptr, action != PowerAction::Alarm),
          action_(action),
          dialog_(dialog),
          start_time_(now)
    {
    }

private:
    PowerAction action_;
    const Dialog& dialog_;
    uint32_t start_time_;
    int remaining_ = 15;
    int y() const
    {
        return dialog_.style.target.y + 145;
    }
    Rect button(bool confirm) const
    {
        return centered(confirm ? 330 : 99, y() - 360 + 78, 183, 58);
    }
    void confirm(uint32_t now)
    {
        (devices_.*dialog_.command)();
        // Desktop commands and touch sleep return. Stop consuming the countdown immediately.
        close(now);
    }
    void click(const hal::Input& e) override
    {
        if (inside(button(false), start_) && inside(button(false), e))
            close(e.time_ms);
        else if (inside(button(true), start_) && inside(button(true), e))
            confirm(e.time_ms);
    }
    bool tick(uint32_t now) override
    {
        if (action_ != PowerAction::Off) return false;
        const int seconds = 15 - int((now - start_time_) / 1000);
        if (remaining_ == seconds) return false;
        remaining_ = seconds;
        if (seconds < 0) confirm(now);
        return true;
    }
    void opened(uint32_t now, std::time_t) override
    {
        tick(now);
    }
    bool content(Canvas& c) const override
    {
        bool off = action_ == PowerAction::Off, shake = action_ == PowerAction::Shake;
        bool ok =
            label(c, 210, 462, y() - 92,
                  action_ == PowerAction::Touch ? "Your device will enter sleepmode." : "Your device will shut down.",
                  Montserrat36, 0xffffff, Align::Left);
        ok &= label(c, 211, 462, y() - (shake ? 37 : 21),
                    off ? "Shut down automatically in " + std::to_string(remaining_) + " seconds." : dialog_.message,
                    Montserrat24, 0xffffff, Align::Left);
        if (shake)
            ok &= label(c, 212, 462, y() - 6, "Shake the device to wake it up.", Montserrat24, 0xffffff, Align::Left);
        ok &= c.RoundRect(213, button(false), 18, Color::FromHex(dialog_.style.border));
        ok &= c.RoundRect(214, button(true), 18, Color::FromHex(dialog_.confirm));
        ok &= label(c, 215, 739, y() + 78, "Cancel", Montserrat24, 0xffffff);
        ok &= label(c, 216, 970, y() + 78, off ? "Shut Down" : "Sleep", Montserrat24, 0xffffff);
        return ok;
    }
};
}  // namespace
PanelPtr powerPanel(hal::HalBase& b, Notices& n, uint32_t now, PowerAction action)
{
    return std::make_unique<Power>(b, n, now, action, dialogs[static_cast<unsigned>(action)]);
}
}  // namespace tab5
