#include "runtime.h"
#include "home.h"
#include "text.h"
#include "theme.h"
#include <apps/app_installer.h>
#include <assets/images.h>
#include <diagnostics.h>
#include <mooncake_ui/core/animator.h>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace ui {
namespace {
constexpr int tabX    = TAB5_BOARD_TAB5X ? 497 : 504;
constexpr int tabY    = TAB5_BOARD_TAB5X ? 321 : 309;
constexpr int suffixX = TAB5_BOARD_TAB5X ? 667 : 692;
constexpr int suffixY = TAB5_BOARD_TAB5X ? 321 : 308;

// Original boot timings with damping ratio 0.8.
constexpr mcui::core::SpringConfig spring(float seconds)
{
    const float omega = 2 * std::numbers::pi_v<float> / (seconds * 1.2f);
    return {omega * omega, 1.6f * omega, 0.1f};
}
}  // namespace

class Runtime::Startup final : public mooncake::AppAbility {
public:
    explicit Startup(Runtime& app) : app_(app)
    {
        setAppInfo().name = "AppStartupAnim";
    }
    void onCreate() override
    {
        open();
    }
    void onOpen() override
    {
        app_.startup_ = this;
        started_ = last_ = app_.now_;
        tab_.SnapTo(785);
        suffix_.SnapTo(suffixX + 618);
    }

    void onRunning() override
    {
        const auto now     = app_.now_;
        const auto elapsed = now - started_;
        const auto delta   = now - last_;
        last_              = now;
        switch (phase_) {
            case Delay:
                if (elapsed >= 400) {
                    phase_   = Tab;
                    started_ = now;
                    tab_.SetTarget(tabY);
                }
                return;
            case Tab:
                tab_.Step(delta, spring(0.6f));
                fade_ = 255 - 255 * std::min<uint32_t>(elapsed, 600) / 600;
                if (!tab_.active) {
                    phase_ = Suffix;
                    fade_  = 0;
                    suffix_.SetTarget(suffixX);
                }
                break;
            case Suffix:
                suffix_.Step(delta, spring(0.4f));
                if (!played_ && suffix_.value < suffixX + 8) {
                    played_ = true;
                    app_.devices_.setSpeakerVolume(80);
                    app_.devices_.playStartupSfx();
                }
                if (!suffix_.active) {
                    phase_   = Hold;
                    started_ = now;
                    app_.devices_.startWifiAp();
                }
                break;
            case Hold:
                if (elapsed >= 1000) close();
                return;
        }
        app_.redraw_ = true;
    }

    void onClose() override
    {
        app_.devices_.setSpeakerVolume(60);
    }

    bool draw(render::Canvas& c) const
    {
        const int16_t y = std::lround(tab_.value);
        const int16_t x = std::lround(suffix_.value);
        if (y < screen.height) {
            if (!c.BlitSurface(100, assets::logo_tab, {tabX, y})) return false;
            if (fade_ && !c.FillRect(101, {tabX, y, assets::logo_tab.width, assets::logo_tab.height},
                                     render::Color::FromHex(0xffffff, fade_)))
                return false;
        }
        if (x < screen.width && !c.BlitSurface(102, assets::logo_suffix, {x, suffixY})) return false;
        return label(c, 103, 1220, 680, "V1.0", Montserrat24, 0xcccccc);
    }

private:
    enum Phase { Delay, Tab, Suffix, Hold };
    Runtime& app_;
    Phase phase_      = Delay;
    uint32_t started_ = 0, last_ = 0;
    uint8_t fade_ = 255;
    bool played_  = false;
    mcui::core::SpringState tab_, suffix_;
};

class Runtime::Launcher final : public mooncake::AppAbility {
public:
    explicit Launcher(Runtime& app) : home(app.devices_), app_(app)
    {
        setAppInfo().name = "AppLauncher";
    }
    void onCreate() override
    {
        open();
    }
    void onOpen() override
    {
        app_.home_ = this;
        app_.renderer_.invalidate();
        onRunning();
    }
    void onRunning() override
    {
        app_.redraw_ |= home.update(app_.now_, app_.devices_.wallTime());
    }
    Home home;

private:
    Runtime& app_;
};

Runtime::Runtime(hal::HalBase& devices, hal::InputSource& input, Renderer& renderer)
    : devices_(devices), input_(input), renderer_(renderer)
{
    startup_id_ = apps_.installApp(std::make_unique<Startup>(*this));
    renderer_.invalidate();
}

Runtime::~Runtime()
{
    apps_.uninstallAllApps();
}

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
            redraw_ |= home_->home.input(event);
        }
    }

    now_ = devices_.millis();
    apps_.update();
    if (startup_ && startup_->currentState() == mooncake::AppAbility::StateSleeping) {
        apps_.uninstallApp(startup_id_);
        startup_ = nullptr;
        apps_.installApp(std::make_unique<Launcher>(*this));
        install_user_apps(apps_);
        return true;
    }
    if (redraw_ && (startup_ || home_)) {
        redraw_ = !renderer_.frame([&](render::Canvas& c) {
            if (!(startup_ ? startup_->draw(c) : home_->home.draw(c))) return false;
            return !cursor_visible_ || c.BlitSurface(0xffff0001u, assets::mouse_cursor, cursor_);
        });
        if (redraw_) APP_LOGE("ui", "Frame submission failed, scheduling a full redraw");
    }
    return true;
}

}  // namespace ui
