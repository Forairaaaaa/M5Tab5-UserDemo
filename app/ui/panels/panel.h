#pragma once
#include <ui/widgets/overlay.h>
#include <ui/widgets/text.h>
#include <ui/widgets/theme.h>
#include <hal/devices.h>
#include <cstdlib>
#include <memory>

namespace ui {
inline bool inside(mcui::render::Rect box, const hal::Input& event)
{
    return box.Contains({event.x, event.y, 1, 1});
}

// Only one peripheral owns the pointer at a time, including during dismissal.
class Panel {
public:
    Panel(hal::HalBase& devices, Notices& notices, PopupStyle style, uint32_t now, const char* title,
          bool closeTone = true);
    virtual ~Panel() = default;
    virtual void input(const hal::Input& event);
    virtual bool update(uint32_t now, std::time_t wall);
    virtual bool draw(mcui::render::Canvas& c) const;
    virtual bool finished() const
    {
        return popup_.state() == Popup::Closed;
    }

protected:
    virtual void opened(uint32_t now, std::time_t wall)
    {
    }
    virtual void closing(uint32_t now)
    {
    }
    virtual bool tick(uint32_t now)
    {
        return false;
    }
    virtual bool additionalBody(const hal::Input&) const
    {
        return false;
    }
    virtual void press(const hal::Input& event)
    {
    }
    virtual void drag(const hal::Input& event)
    {
    }
    virtual void click(const hal::Input& event)
    {
    }
    virtual bool content(mcui::render::Canvas& c) const = 0;
    void close(uint32_t now);
    hal::HalBase& devices_;
    Notices& notices_;
    Popup popup_;
    hal::Input start_{};

private:
    void dismiss(uint32_t now);
    const char* title_;
    bool close_tone_, pressed_ = false, moved_ = false;
};

using PanelPtr = std::unique_ptr<Panel>;
PanelPtr rtcPanel(hal::HalBase&, Notices&, uint32_t now);
enum class PowerAction { Off, Touch, Shake, Alarm };
PanelPtr powerPanel(hal::HalBase&, Notices&, uint32_t now, PowerAction);
PanelPtr sdPanel(hal::HalBase&, Notices&, uint32_t now);
PanelPtr i2cPanel(hal::HalBase&, Notices&, uint32_t now);
PanelPtr gpioPanel(hal::HalBase&, Notices&, uint32_t now);
PanelPtr serialPanel(hal::HalBase&, Notices&, uint32_t now);
PanelPtr micPanel(hal::HalBase&, Notices&, uint32_t now, bool headphone);
PanelPtr musicPanel(hal::HalBase&, Notices&, uint32_t now);
PanelPtr cameraPanel(hal::HalBase&, Notices&, uint32_t now);
}  // namespace ui
