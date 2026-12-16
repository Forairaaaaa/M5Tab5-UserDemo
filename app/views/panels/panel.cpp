#include "panel.h"
#include <audio/tones.h>

namespace tab5 {

Panel::Panel(hal::HalBase& devices, Notices& notices, PopupStyle style, uint32_t now, const char* title, bool closeTone)
    : _devices(devices), _notices(notices), _title(title), _play_close_tone(closeTone)
{
    _popup.open(style, now);
    audio::play_next_tone_progression();
}

void Panel::dismiss(uint32_t now)
{
    _is_pressed = false;
    onClose(now);
    if (_play_close_tone) {
        audio::play_next_tone_progression();
    }
}

void Panel::close(uint32_t now)
{
    if (_popup.close(now)) {
        dismiss(now);
    }
}

void Panel::input(const hal::Input& raw)
{
    if (!_popup.active()) {
        return;
    }
    if (_popup.intercept(raw, containsExtraArea(raw))) {
        if (_popup.state() == Popup::Closing) {
            dismiss(raw.timeMs);
        }
        return;
    }

    if (raw.kind == hal::Input::Down) {
        // Pin the whole gesture to the content that was under the finger.
        _press_offset = contentOffset(raw);
        if (_popup.state() == Popup::Opening) {
            _popup.settle();
            onOpen(raw.timeMs, _wall_time);
        }
    }
    auto event = raw;
    event.x -= _press_offset.x;
    event.y -= _press_offset.y;
    if (event.kind == hal::Input::Down) {
        _press_start = event;
        _is_pressed  = true;
        _has_moved   = false;
        onPress(event);
    } else if (event.kind == hal::Input::Cancel) {
        _is_pressed = false;
    } else if (_is_pressed && (event.kind == hal::Input::Move || event.kind == hal::Input::Up)) {
        _has_moved |= std::abs(event.y - _press_start.y) > 6 || std::abs(event.x - _press_start.x) > 6;
        if (_has_moved) {
            onDrag(event);
        }
        if (event.kind == hal::Input::Up) {
            _is_pressed = false;
            if (!_has_moved) {
                onClick(event);
            }
        }
    }
}

bool Panel::update(uint32_t now, std::time_t wallTime)
{
    _wall_time   = wallTime;
    auto before  = _popup.state();
    bool changed = _popup.update(now);
    if (_popup.state() == Popup::Open) {
        if (before == Popup::Opening) {
            onOpen(now, wallTime);
        } else {
            changed |= onUpdate(now);
        }
    }
    return changed;
}

bool Panel::draw(mcui::render::Canvas& canvas) const
{
    if (!_popup.draw(canvas, 200)) {
        return false;
    }
    return _popup.drawContent(canvas, [&](auto box) {
        if (_title && !label(canvas, 202, box.x + box.width / 2, box.y + 26, _title, Montserrat18, 0xd8d8d8)) {
            return false;
        }
        return onDraw(canvas);
    });
}

}  // namespace tab5
