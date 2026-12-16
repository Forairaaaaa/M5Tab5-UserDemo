#pragma once
#include <cstdint>
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/canvas.h>

namespace tab5 {
class BootView {
public:
    struct Step {
        bool redraw         = false;
        bool suffix_arrived = false;
        bool settled        = false;
        bool finished       = false;
    };
    Step update(uint32_t now);
    bool draw(mcui::render::Canvas& canvas) const;

private:
    enum Phase { Start, Delay, Tab, Suffix, Hold };
    Phase phase_      = Start;
    uint32_t started_ = 0, last_ = 0;
    uint8_t fade_ = 255;
    bool arrived_ = false;
    mcui::core::SpringState tab_, suffix_;
};
}  // namespace tab5
