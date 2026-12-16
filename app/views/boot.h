#pragma once

#include <cstdint>
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/canvas.h>
#include <graphics/entrance.h>

namespace tab5 {

class HomePresenter;

class BootView {
public:
    enum Transition { Cut, Window, BakedWindow };
    explicit BootView(Transition transition = Cut) : _transition(transition), _entrance(transition == BakedWindow)
    {
    }

    struct Step {
        bool redraw    = false;
        bool prepare   = false;
        bool playSound = false;
        bool finished  = false;
    };

    Step update(uint32_t now);
    bool draw(mcui::render::Canvas& canvas, const HomePresenter* preview);

private:
    Transition _transition;
    uint32_t _started  = 0;
    uint8_t _opacity   = 0;
    bool _running      = false;
    bool _prepared     = false;
    bool _sound_played = false;
    mcui::core::SpringState _suffix;
    uint32_t _suffix_elapsed = 0;
    uint8_t _suffix_opacity  = 0;
    HomeEntrance _entrance;
};

}  // namespace tab5
