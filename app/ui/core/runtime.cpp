#include "runtime.h"
#include <ui/home/presenter.h>
#include <assets/images.h>
#include <diagnostics.h>

namespace ui {
Runtime::Runtime(hal::HalBase& devices, hal::InputSource& input, Renderer& renderer)
    : devices_(devices), input_(input), renderer_(renderer)
{
    renderer_.invalidate();
}

Runtime::~Runtime() = default;

bool Runtime::update()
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

    const auto now = devices_.millis();
    if (!home_) {
        const auto result = boot_.update(now, devices_);
        if (result == Boot::Result::Finished) {
            devices_.setSpeakerVolume(60);
            home_ = std::make_unique<HomePresenter>(devices_);
            renderer_.invalidate();
            redraw_ = true;
        } else if (result == Boot::Result::Redraw) {
            redraw_ = true;
        }
    }
    if (home_) redraw_ |= home_->update(now, devices_.wallTime());
    if (redraw_) {
        redraw_ = !renderer_.frame([&](render::Canvas& c) {
            if (!(home_ ? home_->draw(c) : boot_.draw(c))) return false;
            return !cursor_visible_ || c.BlitSurface(0xffff0001u, assets::mouse_cursor, cursor_);
        });
        if (redraw_) APP_LOGE("ui", "Frame submission failed, scheduling a full redraw");
    }
    return true;
}
}  // namespace ui
