#pragma once
#include <hal/devices.h>
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/canvas.h>

namespace ui {
class Boot {
public:
    enum class Result { Idle, Redraw, Finished };
    Result update(uint32_t now, hal::HalBase& devices);
    bool draw(mcui::render::Canvas& canvas) const;

private:
    enum Phase { Start, Delay, Tab, Suffix, Hold };
    Phase phase_      = Start;
    uint32_t started_ = 0, last_ = 0;
    uint8_t fade_ = 255;
    bool played_  = false;
    mcui::core::SpringState tab_, suffix_;
};
}  // namespace ui
