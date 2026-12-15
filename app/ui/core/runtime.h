#pragma once

#include <hal/devices.h>
#include <hal/input.h>
#include <memory>
#include "boot.h"
#include "renderer.h"

namespace ui {

class HomePresenter;

// The platform owns the devices, input source and renderer for the entire session.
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
    hal::HalBase& devices_;
    hal::InputSource& input_;
    Renderer& renderer_;
    Boot boot_;
    std::unique_ptr<HomePresenter> home_;
    render::Point cursor_{};
    bool cursor_visible_ = false;
    bool redraw_         = true;
};

}  // namespace ui
