#pragma once

#include <graphics/renderer.h>
#include <hal/devices.h>
#include <hal/input.h>
#include <views/boot.h>
#include <memory>

namespace tab5 {
class HomePresenter;

// The platform owns the devices, input source and renderer for the entire session.
class App {
public:
    App(hal::HalBase& devices, hal::InputSource& input, Renderer& renderer);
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
    Renderer& renderer_;
    BootView boot_;
    std::unique_ptr<HomePresenter> home_;
    mcui::render::Point cursor_{};
    bool cursor_visible_ = false;
    bool redraw_         = true;
};

}  // namespace tab5
