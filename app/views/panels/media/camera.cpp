#include <views/panels/panel.h>
#include <diagnostics.h>

namespace tab5 {

namespace {

using namespace mcui::render;

constexpr Rect _window_rect  = centered(141, 0, 800, 480);
constexpr Rect _preview_rect = centered(141, 0, 760, 440);

class CameraWindow final : public Panel {
public:
    CameraWindow(hal::HalBase& devices, Notices& notices, uint32_t now)
        : Panel(devices, notices, {centered(598, 0, 74, 74), _window_rect}, now, nullptr)
    {
    }

    ~CameraWindow() override
    {
        stop();
    }

    void input(const hal::Input& event) override
    {
        if (_is_closing || _popup.state() == Popup::Closing) {
            return;
        }
        if (_popup.state() == Popup::Opening) {
            if (event.kind == hal::Input::Down) {
                _pressed_outside = !inside(_window_rect, event);
            }
            if (event.kind == hal::Input::Up && _pressed_outside && !inside(_window_rect, event)) {
                close(event.time_ms);
            }
            if (event.kind == hal::Input::Up || event.kind == hal::Input::Cancel) {
                _pressed_outside = false;
            }
            return;
        }
        if (_pressed_outside) {
            if (event.kind == hal::Input::Up && !inside(_window_rect, event)) {
                request_close(event.time_ms);
            }
            if (event.kind == hal::Input::Up || event.kind == hal::Input::Cancel || event.kind == hal::Input::Down) {
                _pressed_outside = false;
            }
            if (event.kind != hal::Input::Down) {
                return;
            }
        }
        Panel::input(event);
    }

private:
    hal::CameraFrame _frame;
    bool _is_fullscreen   = false;
    bool _capture_started = false;
    bool _stop_requested  = false;
    bool _is_closing      = false;
    bool _capture_failed  = false;
    bool _pressed_outside = false;
    uint32_t _started_at  = 0;

    void stop()
    {
        _frame = {};
        if (_capture_started && !_stop_requested) {
            _devices.stopCameraCapture();
        }
        _stop_requested = true;
    }

    void request_close(uint32_t now)
    {
        if (!_capture_started) {
            return close(now);
        }
        stop();
        _is_closing = true;
    }

    // Defer shrinking the popup until the camera task has acknowledged stop.
    bool containsExtraArea(const hal::Input&) const override
    {
        return true;
    }

    void onClick(const hal::Input& event) override
    {
        if (_frame && (_is_fullscreen || (inside(_preview_rect, _press_start) && inside(_preview_rect, event)))) {
            _is_fullscreen = !_is_fullscreen;
        } else if (!inside(_window_rect, _press_start) && !inside(_window_rect, event)) {
            request_close(event.time_ms);
        }
    }

    bool onUpdate(uint32_t now) override
    {
        if (_is_closing) {
            if (_devices.isCameraCapturing()) {
                return false;
            }
            close(now);
            return true;
        }
        if (_capture_failed) {
            return false;
        }
        if (!_capture_started) {
            _devices.startCameraCapture();
            _started_at      = now;
            _capture_started = true;
        }
        if (_devices.cameraFailed() || (!_devices.isCameraCapturing() && now - _started_at >= 1000)) {
            APP_LOGE("camera", "Capture unavailable or ended unexpectedly (session %lu)",
                     static_cast<unsigned long>(_frame.session()));
            _capture_failed = true;
            _is_fullscreen  = false;
            stop();
            return true;
        }
        auto next = _devices.takeCameraFrame();
        if (!next) {
            return false;
        }
        _frame = std::move(next);
        return true;
    }

    bool onDraw(Canvas& canvas) const override
    {
        if (!_frame) {
            return label(canvas, 210, 781, 336,
                         _is_closing       ? "Closing Camera ..."
                         : _capture_failed ? "Camera unavailable"
                                           : "Opening Camera ...",
                         Montserrat24, 0xfafafa);
        }
        // The compositor reads synchronously into its own surfaces. The current
        // frame remains borrowed for exposes until replacement or stop.
        auto source = SurfaceView::FromRgb565(_frame.pixels(), _frame.width, _frame.height, _frame.stride_bytes / 2);
        if (_is_fullscreen) {
            return canvas.BlitSurface(211, source, {}, _frame.sequence());
        }
        constexpr Rect crop{(hal::CameraFrame::width - _preview_rect.width) / 2,
                            (hal::CameraFrame::height - _preview_rect.height) / 2, _preview_rect.width,
                            _preview_rect.height};
        return canvas.BlitSubSurface(211, source, crop, {_preview_rect.x, _preview_rect.y}, _frame.sequence());
    }
};

}  // namespace

PanelPtr cameraPanel(hal::HalBase& devices, Notices& notices, uint32_t now)
{
    return std::make_unique<CameraWindow>(devices, notices, now);
}

}  // namespace tab5
