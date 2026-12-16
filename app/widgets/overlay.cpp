#include "overlay.h"
#include <graphics/text.h>
#include <graphics/theme.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace tab5 {
using namespace mcui::render;
namespace {
// Original 0.4 s springs, bounce 0.2 for windows and 0.3 for messages.
constexpr mcui::core::SpringConfig popupSpring{171.35f, 20.94f, 0.5f};
constexpr mcui::core::SpringConfig noticeSpring{171.35f, 18.33f, 0.5f};
bool contains(Rect rect, const hal::Input& event)
{
    return rect.Contains({event.x, event.y, 1, 1});
}
}  // namespace

bool Popup::open(PopupStyle style, uint32_t now)
{
    if (state_ != Closed) return false;
    style_   = style;
    state_   = Opening;
    last_    = now;
    opacity_ = 255;
    progress_.SnapTo(0);
    progress_.SetTarget(1000);
    return true;
}

bool Popup::close(uint32_t now)
{
    if (state_ != Opening && state_ != Open) return false;
    state_ = Closing;
    last_ = closed_at_ = now;
    progress_.SetTarget(0);
    return true;
}

bool Popup::update(uint32_t now)
{
    if (state_ != Opening && state_ != Closing) return false;
    progress_.Step(now - last_, popupSpring);
    last_ = now;
    if (state_ == Closing) {
        opacity_ = 255 - 255 * std::min<uint32_t>(now - closed_at_, 800) / 800;
        if (!opacity_) state_ = Closed;
    } else if (!progress_.active) {
        state_ = Open;
    }
    return true;
}

Rect Popup::bounds() const
{
    const auto blend = [&](int a, int b) { return int16_t(std::lround(a + (b - a) * progress_.value / 1000)); };
    auto a           = style_.source;
    auto b           = style_.target;
    return {blend(a.x, b.x), blend(a.y, b.y), blend(a.width, b.width), blend(a.height, b.height)};
}

Popup::Target Popup::target(const hal::Input& event, bool allowOutside) const
{
    if (state_ == Closed) return None;
    if (state_ != Open) return Consume;
    auto box = bounds();
    if (style_.closeDot && contains({int16_t(box.Right() - 70), int16_t(box.y - 14), 80, 80}, event)) return Dot;
    if (contains(box, event) || allowOutside) return None;
    return style_.closeOutside ? Background : Consume;
}

bool Popup::intercept(const hal::Input& event, bool allowOutside)
{
    const auto hit = target(event, allowOutside);
    if (event.kind == hal::Input::Down) capture_ = hit;
    if (capture_ == None) return false;
    if (event.kind == hal::Input::Move && hit != capture_) capture_ = Consume;
    if (event.kind == hal::Input::Up || event.kind == hal::Input::Cancel) {
        const auto previous = std::exchange(capture_, None);
        if (event.kind == hal::Input::Up && previous == hit && (hit == Dot || hit == Background)) close(event.time_ms);
    }
    return true;
}

bool Popup::draw(Canvas& canvas, uint32_t id) const
{
    if (state_ == Closed) return true;
    auto box    = bounds();
    auto fill   = Color::FromHex(style_.fill);
    auto border = Color::FromHex(style_.border);
    fill.a = border.a = opacity_;
    if (!canvas.RoundRect(id, box, 24, fill, 1, border)) return false;
    if (style_.closeDot && state_ != Closing && box.width >= 60 && box.height >= 52)
        return canvas.RoundRect(id + 1, {int16_t(box.Right() - 40), int16_t(box.y + 16), 20, 20}, 10,
                                Color::FromHex(0xff5f57));
    return true;
}

Rect Notices::Item::bounds() const
{
    const auto width = int16_t(std::lround(w.value));
    return {int16_t(364 - width / 2), int16_t(std::lround(y.value)), width, 80};
}

void Notices::Item::close()
{
    closing = true;
    y.SetTarget(-100);
    w.SetTarget(320);
}

void Notices::stack()
{
    int depth = 0;
    for (size_t i = count_; i > 0; --i) {
        auto& item = items_[i - 1];
        if (item.closing) continue;
        item.y.SetTarget(16 + depth * (12 - 2 * depth));
        item.w.SetTarget(640 - depth * 40);
        ++depth;
    }
}

void Notices::show(std::string message, uint32_t now, uint32_t duration)
{
    if (message.empty()) return;
    if (count_ == items_.size()) {
        std::move(items_.begin() + 1, items_.end(), items_.begin());
        --count_;
    }
    auto& item = items_[count_++];
    item       = {};
    if (++key_ == 0) ++key_;
    item.key      = key_;
    item.last     = now;
    item.width    = Montserrat24.MeasureText(message.data(), message.size()).width;
    item.message  = std::move(message);
    item.duration = duration;
    if (item.width > 580) item.duration = std::max<uint32_t>(duration, 1200 + (item.width - 580) * 12);
    item.y.SnapTo(-100);
    item.w.SnapTo(320);
    stack();
}

bool Notices::update(uint32_t now)
{
    bool changed = false;
    for (size_t i = 0; i < count_;) {
        auto& item       = items_[i];
        const auto delta = now - item.last;
        item.last        = now;
        changed |= item.y.Step(delta, noticeSpring);
        changed |= item.w.Step(delta, noticeSpring);
        if (item.closing && !item.y.active && !item.w.active) {
            std::move(items_.begin() + i + 1, items_.begin() + count_, items_.begin() + i);
            items_[--count_] = {};
            stack();
            changed = true;
            continue;
        }
        if (!item.closing) {
            if (!item.settled && !item.y.active && !item.w.active) {
                item.settled = true;
                item.opened  = now;
            }
            if (item.settled) {
                const auto elapsed = now - item.opened;
                if (elapsed >= item.duration) {
                    item.close();
                    changed = true;
                } else if (item.width > 580 && elapsed > 600) {
                    const auto offset = std::min<int>((elapsed - 600) / 12, item.width - 580);
                    changed |= std::exchange(item.offset, offset) != offset;
                }
            }
        }
        ++i;
    }
    return changed;
}

uint32_t Notices::hit(const hal::Input& event) const
{
    for (size_t i = count_; i > 0; --i)
        if (contains(items_[i - 1].bounds(), event)) return items_[i - 1].key;
    return 0;
}

bool Notices::intercept(const hal::Input& event)
{
    const auto key = hit(event);
    if (event.kind == hal::Input::Down) {
        capture_ = key;
        dragged_ = false;
    }
    if (!capture_) return false;
    if (event.kind == hal::Input::Move && key != capture_) dragged_ = true;
    if (event.kind == hal::Input::Up || event.kind == hal::Input::Cancel) {
        if (!dragged_ && event.kind == hal::Input::Up && key == capture_) {
            for (auto& item : items_)
                if (item.key == key) item.close();
        }
        capture_ = 0;
    }
    return true;
}

bool Notices::draw(Canvas& canvas) const
{
    for (size_t i = 0; i < count_; ++i) {
        const auto& item = items_[i];
        const auto box   = item.bounds();
        if (box.Bottom() <= 0) continue;
        const auto id = uint32_t(0xff0000 + i * 2);
        if (!canvas.RoundRect(id, box, 24, Color::FromHex(0x383838), 1, Color::FromHex(0x222222))) return false;
        const auto width = int16_t(std::min<int>(580, box.width - 24));
        const Rect clip{int16_t(364 - width / 2), box.y, width, box.height};
        if (!canvas.PushClip(clip)) return false;
        const int x   = item.width > 580 ? 74 - item.offset : 364 - item.width / 2;
        const bool ok = label(canvas, id + 1, x, box.y + 40, item.message, Montserrat24, 0xf4f3f3, Align::Left);
        canvas.PopClip();
        if (!ok) return false;
    }
    return true;
}
}  // namespace tab5
