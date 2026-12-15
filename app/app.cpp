#include "app.h"
#include <ui/home/presenter.h>
#include <assets/images.h>
#include <diagnostics.h>

namespace tab5 {
App::App(hal::HalBase& devices, hal::InputSource& input, ui::Renderer& renderer)
    : devices_(devices), input_(input), renderer_(renderer)
{
    renderer_.invalidate();
}

App::~App() = default;

bool App::pollInput()
{
    hal::Input event{};
    while (input_.poll(event)) {
        if (event.kind == hal::Input::Quit) return false;
        if (event.kind == hal::Input::Expose) {
            renderer_.invalidate();
            redraw_ = true;
        } else if (event.kind == hal::Input::Cursor || event.kind == hal::Input::HideCursor) {
            cursor_visible_ = event.kind == hal::Input::Cursor;
            cursor_         = {event.x, event.y};
            redraw_         = true;
        } else if (home_) {
            redraw_ |= home_->input(event);
        }
    }

    return true;
}

void App::updateBoot(uint32_t now)
{
    const auto step = boot_.update(now);
    redraw_ |= step.redraw;
    // A delayed frame can cross both animation milestones at once.
    if (step.suffix_arrived) {
        devices_.setSpeakerVolume(80);
        devices_.playStartupSfx();
    }
    if (step.settled) devices_.startWifiAp();
    if (step.finished) {
        devices_.setSpeakerVolume(60);
        home_ = std::make_unique<ui::HomePresenter>(devices_);
        renderer_.invalidate();
        redraw_ = true;
    }
}

bool App::update()
{
    if (!pollInput()) return false;
    const auto now = devices_.millis();
    if (!home_) updateBoot(now);
    if (home_) redraw_ |= home_->update(now, devices_.wallTime());
    if (redraw_) {
        redraw_ = !renderer_.frame([&](mcui::render::Canvas& c) {
            if (!(home_ ? home_->draw(c) : boot_.draw(c))) return false;
            return !cursor_visible_ || c.BlitSurface(0xffff0001u, assets::mouse_cursor, cursor_);
        });
        if (redraw_) APP_LOGE("app", "Frame submission failed, scheduling a full redraw");
    }
    return true;
}
}  // namespace tab5
