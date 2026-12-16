#pragma once

#include <cstdint>
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/canvas.h>

namespace tab5 {

class BootView {
public:
    struct Step {
        bool redraw        = false;
        bool suffixArrived = false;
        bool settled       = false;
        bool finished      = false;
    };

    Step update(uint32_t now);
    bool draw(mcui::render::Canvas& canvas) const;

private:
    enum Phase { Start, Delay, Tab, Suffix, Hold };

    Phase _phase         = Start;
    uint32_t _started    = 0;
    uint32_t _last       = 0;
    uint8_t _fade        = 255;
    bool _suffix_arrived = false;
    mcui::core::SpringState _tab;
    mcui::core::SpringState _suffix;
};

}  // namespace tab5
