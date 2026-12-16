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
        bool redraw        = false;
        bool prepare       = false;
        bool suffixArrived = false;
        bool finished      = false;
    };

    Step update(uint32_t now);
    bool draw(mcui::render::Canvas& canvas, const HomePresenter* preview);

private:
    enum Phase { Start, Prepare, Delay, Tab, Suffix, Hold, Enter };

    Transition _transition;
    Phase _phase         = Start;
    uint32_t _started    = 0;
    uint32_t _last       = 0;
    uint8_t _fade        = 255;
    bool _suffix_arrived = false;
    mcui::core::SpringState _tab;
    mcui::core::SpringState _suffix;
    HomeEntrance _entrance;
};

}  // namespace tab5
