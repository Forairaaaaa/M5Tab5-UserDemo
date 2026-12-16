#include <views/panels/panel.h>
#include <diagnostics.h>

namespace tab5 {
namespace {
using namespace mcui::render;
constexpr Rect window = centered(141, 0, 800, 480), preview = centered(141, 0, 760, 440);
class Camera final : public Panel {
public:
    Camera(hal::HalBase& b, Notices& n, uint32_t now) : Panel(b, n, {centered(598, 0, 74, 74), window}, now, nullptr)
    {
    }
    ~Camera() override
    {
        stop();
    }
    void input(const hal::Input& e) override
    {
        if (stopping_ || popup_.state() == Popup::Closing) return;
        if (popup_.state() == Popup::Opening) {
            if (e.kind == hal::Input::Down) cancel_ = !inside(window, e);
            if (e.kind == hal::Input::Up && cancel_ && !inside(window, e)) close(e.time_ms);
            if (e.kind == hal::Input::Up || e.kind == hal::Input::Cancel) cancel_ = false;
            return;
        }
        if (cancel_) {
            if (e.kind == hal::Input::Up && !inside(window, e)) requestClose(e.time_ms);
            if (e.kind == hal::Input::Up || e.kind == hal::Input::Cancel || e.kind == hal::Input::Down) cancel_ = false;
            if (e.kind != hal::Input::Down) return;
        }
        Panel::input(e);
    }

private:
    hal::CameraFrame frame_;
    bool full_ = false, started_ = false, stopped_ = false, stopping_ = false, failed_ = false, cancel_ = false;
    uint32_t started_at_ = 0;
    void stop()
    {
        frame_ = {};
        if (started_ && !stopped_) devices_.stopCameraCapture();
        stopped_ = true;
    }
    void requestClose(uint32_t now)
    {
        if (!started_) return close(now);
        stop();
        stopping_ = true;
    }
    // Defer shrinking the popup until the camera task has acknowledged stop.
    bool additionalBody(const hal::Input&) const override
    {
        return true;
    }
    void click(const hal::Input& e) override
    {
        if (frame_ && (full_ || (inside(preview, start_) && inside(preview, e))))
            full_ = !full_;
        else if (!inside(window, start_) && !inside(window, e))
            requestClose(e.time_ms);
    }
    bool tick(uint32_t now) override
    {
        if (stopping_) {
            if (devices_.isCameraCapturing()) return false;
            close(now);
            return true;
        }
        if (failed_) return false;
        if (!started_) {
            devices_.startCameraCapture();
            started_at_ = now;
            started_    = true;
        }
        if (devices_.cameraFailed() || (!devices_.isCameraCapturing() && now - started_at_ >= 1000)) {
            APP_LOGE("camera", "Capture unavailable or ended unexpectedly (session %lu)",
                     static_cast<unsigned long>(frame_.session()));
            failed_ = true;
            full_   = false;
            stop();
            return true;
        }
        auto next = devices_.takeCameraFrame();
        if (!next) return false;
        frame_ = std::move(next);
        return true;
    }
    bool content(Canvas& c) const override
    {
        if (!frame_)
            return label(c, 210, 781, 336,
                         stopping_ ? "Closing Camera ..."
                         : failed_ ? "Camera unavailable"
                                   : "Opening Camera ...",
                         Montserrat24, 0xfafafa);
        // The compositor reads synchronously into its own surfaces. The current
        // frame remains borrowed for exposes until replacement or stop.
        auto source = SurfaceView::FromRgb565(frame_.pixels(), frame_.width, frame_.height, frame_.stride_bytes / 2);
        if (full_) return c.BlitSurface(211, source, {}, frame_.sequence());
        constexpr Rect crop{(hal::CameraFrame::width - preview.width) / 2,
                            (hal::CameraFrame::height - preview.height) / 2, preview.width, preview.height};
        return c.BlitSubSurface(211, source, crop, {preview.x, preview.y}, frame_.sequence());
    }
};
}  // namespace
PanelPtr cameraPanel(hal::HalBase& b, Notices& n, uint32_t now)
{
    return std::make_unique<Camera>(b, n, now);
}
}  // namespace tab5
