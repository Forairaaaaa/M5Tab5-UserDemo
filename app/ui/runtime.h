#pragma once

#include <hal/devices.h>
#include <hal/input.h>
#include <mooncake.h>
#include "renderer.h"

namespace ui {

// One owner drives Mooncake, input and composition. The platform owns all three services.
class Runtime {
public:
    Runtime(hal::HalBase& devices, hal::InputSource& input, Renderer& renderer);
    ~Runtime();
    Runtime(const Runtime&)            = delete;
    Runtime& operator=(const Runtime&) = delete;

    bool update();
    bool runningHome() const
    {
        return home_ != nullptr;
    }

private:
    class Startup;
    class Launcher;
    hal::HalBase& devices_;
    hal::InputSource& input_;
    Renderer& renderer_;
    mooncake::Mooncake apps_;
    Startup* startup_ = nullptr;
    Launcher* home_   = nullptr;
    int startup_id_   = -1;
    uint32_t now_     = 0;
    render::Point cursor_{};
    bool cursor_visible_ = false;
    bool redraw_         = true;
};

}  // namespace ui
