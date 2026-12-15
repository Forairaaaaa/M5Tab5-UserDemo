#include "panel.h"
#include <apps/utils/audio/audio.h>

namespace ui {
Panel::Panel(hal::HalBase& devices, Notices& notices, PopupStyle style, uint32_t now, const char* title, bool closeTone)
    : devices_(devices), notices_(notices), title_(title), close_tone_(closeTone)
{
    popup_.open(style, now);
    audio::play_next_tone_progression();
}

void Panel::dismiss(uint32_t now)
{
    pressed_ = false;
    closing(now);
    if (close_tone_) audio::play_next_tone_progression();
}

void Panel::close(uint32_t now)
{
    if (popup_.close(now)) dismiss(now);
}

void Panel::input(const hal::Input& event)
{
    auto before = popup_.state();
    if (popup_.intercept(event, additionalBody(event))) {
        if (before == Popup::Open && popup_.state() == Popup::Closing) dismiss(event.time_ms);
        return;
    }
    if (before != Popup::Open) return;
    if (event.kind == hal::Input::Down) {
        start_   = event;
        pressed_ = true;
        moved_   = false;
        press(event);
    } else if (event.kind == hal::Input::Cancel) {
        pressed_ = false;
    } else if (pressed_ && (event.kind == hal::Input::Move || event.kind == hal::Input::Up)) {
        moved_ |= std::abs(event.y - start_.y) > 6 || std::abs(event.x - start_.x) > 6;
        if (moved_) drag(event);
        if (event.kind == hal::Input::Up) {
            pressed_ = false;
            if (!moved_) click(event);
        }
    }
}

bool Panel::update(uint32_t now, std::time_t wall)
{
    auto before  = popup_.state();
    bool changed = popup_.update(now);
    if (popup_.state() == Popup::Open) {
        if (before == Popup::Opening)
            opened(now, wall);
        else
            changed |= tick(now);
    }
    return changed;
}

bool Panel::draw(mcui::render::Canvas& c) const
{
    if (!popup_.draw(c, 200)) return false;
    if (popup_.state() != Popup::Open) return true;
    auto box = popup_.bounds();
    if (title_ && !label(c, 202, box.x + box.width / 2, box.y + 26, title_, Montserrat18, 0xd8d8d8)) return false;
    return content(c);
}
}  // namespace ui
