#pragma once

#include <widgets/overlay.h>
#include <graphics/text.h>
#include <graphics/theme.h>
#include <hal/devices.h>
#include <cstdlib>
#include <memory>

namespace tab5 {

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
    virtual bool update(uint32_t now, std::time_t wallTime);
    virtual bool draw(mcui::render::Canvas& canvas) const;

    virtual bool finished() const
    {
        return _popup.state() == Popup::Closed;
    }

protected:
    // Canvas clips are specified in screen coordinates, even under a translation.
    static bool pushClip(mcui::render::Canvas& canvas, mcui::render::Rect box)
    {
        const auto translation = canvas.Transform();
        box.x += int16_t(translation.tx);
        box.y += int16_t(translation.ty);
        return canvas.PushClip(box);
    }

    virtual void onOpen(uint32_t now, std::time_t wallTime)
    {
    }

    virtual void onClose(uint32_t now)
    {
    }

    virtual bool onUpdate(uint32_t now)
    {
        return false;
    }

    virtual bool containsExtraArea(const hal::Input&) const
    {
        return false;
    }

    virtual void onPress(const hal::Input& event)
    {
    }

    virtual void onDrag(const hal::Input& event)
    {
    }

    virtual void onClick(const hal::Input& event)
    {
    }

    virtual bool onDraw(mcui::render::Canvas& canvas) const = 0;
    void close(uint32_t now);

    hal::HalBase& _devices;
    Notices& _notices;
    Popup _popup;
    hal::Input _press_start{};

private:
    void dismiss(uint32_t now);

    const char* _title;
    bool _play_close_tone;
    bool _is_pressed = false;
    bool _has_moved  = false;
};

enum class PowerAction { Off, Touch, Shake, Alarm };
using PanelPtr = std::unique_ptr<Panel>;

PanelPtr rtcPanel(hal::HalBase& devices, Notices& notices, uint32_t now);
PanelPtr powerPanel(hal::HalBase& devices, Notices& notices, uint32_t now, PowerAction action);
PanelPtr sdPanel(hal::HalBase& devices, Notices& notices, uint32_t now);
PanelPtr i2cPanel(hal::HalBase& devices, Notices& notices, uint32_t now);
PanelPtr gpioPanel(hal::HalBase& devices, Notices& notices, uint32_t now);
PanelPtr serialPanel(hal::HalBase& devices, Notices& notices, uint32_t now);
PanelPtr micPanel(hal::HalBase& devices, Notices& notices, uint32_t now, bool headphone);
PanelPtr musicPanel(hal::HalBase& devices, Notices& notices, uint32_t now);
PanelPtr cameraPanel(hal::HalBase& devices, Notices& notices, uint32_t now);

}  // namespace tab5
