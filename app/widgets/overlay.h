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
    uint32_t fill     = 0x232323;
    uint32_t border   = 0;
    bool closeDot     = false;
    bool closeOutside = true;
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
    bool draw(mcui::render::Canvas& canvas, uint32_t id) const;
    mcui::render::Rect bounds() const;

    // Panel layouts use settled screen coordinates. Reveal them around the moving
    // centre without scaling text or changing hit targets during the spring.
    template <typename Draw>
    bool drawContent(mcui::render::Canvas& canvas, Draw draw) const
    {
        if (_state == Open) {
            return draw(_style.target);
        }
        if (_state != Opening) {
            return true;
        }
        const auto box    = bounds();
        const auto target = _style.target;
        const int dx      = box.x + box.width / 2 - (target.x + target.width / 2);
        const int dy      = box.y + box.height / 2 - (target.y + target.height / 2);
        if (!canvas.PushClip(
                {int16_t(box.x + 1), int16_t(box.y + 1), int16_t(box.width - 2), int16_t(box.height - 2)})) {
            return false;
        }
        if (!canvas.PushTransform(mcui::render::Matrix2D::Translate(dx, dy))) {
            canvas.PopClip();
            return false;
        }
        const bool ok = draw(target);
        canvas.PopTransform();
        canvas.PopClip();
        return ok;
    }

    // Body controls own their own gestures. Background and close-dot gestures
    // stay captured through release, even while the window is closing.
    bool intercept(const hal::Input& event, bool allowOutside = false);

private:
    enum Target { None, Consume, Dot, Background };

    Target target(const hal::Input& event, bool allowOutside) const;
    Target _capture = None;
    PopupStyle _style{};
    State _state = Closed;
    mcui::core::SpringState _progress;
    uint32_t _last      = 0;
    uint32_t _closed_at = 0;
    uint8_t _opacity    = 255;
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
