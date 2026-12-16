#pragma once

#include <hal/input.h>
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/canvas.h>
#include <array>
#include <string>

namespace tab5 {

constexpr mcui::render::Rect centered(int x, int y, int width, int height)
{
    return {int16_t(640 + x - width / 2), int16_t(360 + y - height / 2), int16_t(width), int16_t(height)};
}

struct PopupStyle {
    mcui::render::Rect source;
    mcui::render::Rect target;
    uint32_t fill   = 0x232323;
    uint32_t border = 0;
    bool closeDot   = false;
};

class Popup {
public:
    enum State { Closed, Opening, Open, Closing };

    State state() const
    {
        return _state;
    }

    bool open(PopupStyle style, uint32_t now);
    bool close(uint32_t now);
    bool update(uint32_t now);
    bool active() const
    {
        return _state == Opening || _state == Open;
    }

    float progress() const
    {
        return _progress;
    }

    void resume(float progress, uint32_t now);
    void settle();
    mcui::render::Rect bounds(mcui::render::Rect target = {}) const;
    mcui::render::Point offset(mcui::render::Rect target = {}) const;
    bool draw(mcui::render::Canvas& canvas, uint32_t id, mcui::render::Rect target = {}) const;

    template <typename Draw>
    bool drawContent(mcui::render::Canvas& canvas, Draw draw, mcui::render::Rect target = {}) const
    {
        if (_state == Closed) {
            return true;
        }
        if (target.Empty()) {
            target = _style.target;
        }
        if (_state == Open) {
            return draw(target);
        }
        const auto box   = bounds(target);
        const auto shift = offset(target);
        if (!canvas.PushClip(
                {int16_t(box.x + 8), int16_t(box.y + 8), int16_t(box.width - 16), int16_t(box.height - 16)})) {
            return false;
        }
        if (!canvas.PushTransform(mcui::render::Matrix2D::Translate(shift.x, shift.y))) {
            canvas.PopClip();
            return false;
        }
        const bool ok = draw(target);
        canvas.PopTransform();
        canvas.PopClip();
        return ok;
    }

    bool intercept(const hal::Input& event, bool allowOutside = false);

private:
    enum Target { None, Consume, Dot, Background };

    Target target(const hal::Input& event, bool allowOutside) const;
    Target _capture = None;
    mcui::render::Point _down{};
    PopupStyle _style{};
    State _state       = Closed;
    float _progress    = 0;
    float _from        = 0;
    uint32_t _started  = 0;
    uint32_t _duration = 0;
};

class Notices {
public:
    void show(std::string message, uint32_t now, uint32_t duration = 1600);
    bool update(uint32_t now);
    bool intercept(const hal::Input& event);
    bool draw(mcui::render::Canvas& canvas) const;

    size_t size() const
    {
        return _count;
    }

private:
    struct Item {
        std::string message;
        uint32_t key      = 0;
        uint32_t last     = 0;
        uint32_t opened   = 0;
        uint32_t duration = 0;
        int width         = 0;
        int offset        = 0;
        bool closing      = false;
        bool settled      = false;
        mcui::core::SpringState y;
        mcui::core::SpringState w;
        mcui::render::Rect bounds() const;
        void close();
    };

    void stack();
    uint32_t hit(const hal::Input& event) const;

    std::array<Item, 3> _items;
    size_t _count     = 0;
    uint32_t _key     = 0;
    uint32_t _capture = 0;
    bool _dragged     = false;
};

}  // namespace tab5
