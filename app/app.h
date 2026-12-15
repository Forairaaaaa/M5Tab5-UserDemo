#pragma once

#include <hal/devices.h>
#include <hal/input.h>
#include <ui/core/boot.h>
#include <ui/core/renderer.h>
#include <memory>

namespace ui {
class HomePresenter;
}

namespace tab5 {

// The platform owns the devices, input source and renderer for the entire session.
class App {
public:
    App(hal::HalBase& devices, hal::InputSource& input, ui::Renderer& renderer);
    ~App();
    App(const App&)            = delete;
    App& operator=(const App&) = delete;

    // Run one iteration. A quit event ends the platform loop.
    bool update();
    bool runningHome() const
    {
        return home_ != nullptr;
    }

private:
    bool pollInput();
    void updateBoot(uint32_t now);

    hal::HalBase& devices_;
    hal::InputSource& input_;
    ui::Renderer& renderer_;
    ui::Boot boot_;
    std::unique_ptr<ui::HomePresenter> home_;
    mcui::render::Point cursor_{};
    bool cursor_visible_ = false;
    bool redraw_         = true;
};

}  // namespace tab5
