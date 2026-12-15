#pragma once

#include <hal/input.h>
#include <algorithm>
#include <array>
#include <mutex>

namespace tab5 {

// The pointer that started a drag keeps it until release or cancellation.
// HID reports may arrive on a different task while the UI reads touch.
class PointerInput final : public hal::InputSource {
public:
    bool poll(hal::Input& event) override
    {
        std::lock_guard guard(lock_);
        if (!count_) return false;
        event = queue_[head_];
        head_ = (head_ + 1) % queue_.size();
        --count_;
        return true;
    }

    void touch(uint32_t now, bool pressed, uint16_t rawX = 0, uint16_t rawY = 0)
    {
        std::lock_guard guard(lock_);
        if (wake_ != Awake) {
            if (wake_ == Release && !pressed)
                wake_ = Press;
            else if (wake_ == Press && pressed)
                wake_ = Lift;
            else if (wake_ == Lift && !pressed)
                wake_ = Ready;
            return;
        }
        if (pressed && (rawX >= 720 || rawY >= 1280)) {
            cancel(now, touch_);
            touch_.down = true;  // Wait for a real release before accepting another press.
            return;
        }
        update(now, touch_, pressed, pressed ? 1279 - rawY : touch_.x, pressed ? rawX : touch_.y);
    }

    void touchError(uint32_t now)
    {
        std::lock_guard guard(lock_);
        cancel(now, touch_);
    }

    void mouse(uint32_t now, int dx, int dy, bool left)
    {
        std::lock_guard guard(lock_);
        const int16_t x = std::clamp(mouse_.x + dx, 0, 1279);
        const int16_t y = std::clamp(mouse_.y + dy, 0, 719);
        if (wake_ != Awake) {
            mouse_ = {x, y, left};
        } else {
            if (!connected_ || x != mouse_.x || y != mouse_.y) push({hal::Input::Cursor, now, x, y});
            update(now, mouse_, left, x, y);
        }
        connected_ = true;
    }

    void disconnect(uint32_t now)
    {
        std::lock_guard guard(lock_);
        cancel(now, mouse_);
        mouse_.down = false;
        if (connected_) push({hal::Input::HideCursor, now});
        connected_ = false;
    }

    void suspend(uint32_t now)
    {
        std::lock_guard guard(lock_);
        head_ = count_ = 0;
        owner_         = nullptr;
        push({hal::Input::Cancel, now});
        wake_ = Release;
    }

    bool wakeReady()
    {
        std::lock_guard guard(lock_);
        return wake_ == Ready;
    }

    void resume(uint32_t now)
    {
        std::lock_guard guard(lock_);
        if (wake_ != Ready) return;
        touch_.down = false;
        wake_       = Awake;
        if (connected_) push({hal::Input::Cursor, now, mouse_.x, mouse_.y});
    }

private:
    struct Pointer {
        int16_t x = 0, y = 0;
        bool down = false;
    };
    void cancel(uint32_t now, Pointer& pointer)
    {
        if (owner_ != &pointer) return;
        owner_ = nullptr;
        push({hal::Input::Cancel, now});
    }

    void update(uint32_t now, Pointer& pointer, bool down, int16_t x, int16_t y)
    {
        const auto previous = pointer;
        pointer             = {x, y, down};
        if (!previous.down && down && !owner_) {
            owner_ = &pointer;
            push({hal::Input::Down, now, x, y});
        } else if (owner_ == &pointer) {
            if (!down) {
                owner_ = nullptr;
                push({hal::Input::Up, now, x, y});
            } else if (previous.x != x || previous.y != y) {
                push({hal::Input::Move, now, x, y});
            }
        }
    }

    void push(hal::Input event)
    {
        if (count_ == queue_.size()) {
            // Missing an edge must never turn an interrupted drag into a click.
            owner_           = nullptr;
            head_            = 0;
            count_           = 1;
            queue_[0]        = {hal::Input::Cancel, event.time_ms};
            queue_[count_++] = {connected_ ? hal::Input::Cursor : hal::Input::HideCursor, event.time_ms, mouse_.x,
                                mouse_.y};
            if (event.kind != hal::Input::Cursor && event.kind != hal::Input::HideCursor) return;
        }
        queue_[(head_ + count_++) % queue_.size()] = event;
    }

    enum Wake { Awake, Release, Press, Lift, Ready } wake_ = Awake;
    std::mutex lock_;
    Pointer mouse_{640, 360}, touch_;
    Pointer* owner_ = nullptr;
    bool connected_ = false;
    std::array<hal::Input, 64> queue_{};
    size_t head_ = 0, count_ = 0;
};
}  // namespace tab5
