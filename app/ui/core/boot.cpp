#include "boot.h"
#include "renderer.h"
#include <ui/widgets/text.h>
#include <ui/widgets/theme.h>
#include <assets/images.h>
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

Boot::Result Boot::update(uint32_t now, hal::HalBase& devices)
{
    const auto elapsed = now - started_;
    const auto delta   = now - last_;
    last_              = now;
    switch (phase_) {
        case Start:
            phase_   = Delay;
            started_ = now;
            tab_.SnapTo(785);
            suffix_.SnapTo(suffixX + 618);
            return Result::Redraw;
        case Delay:
            if (elapsed >= 400) {
                phase_   = Tab;
                started_ = now;
                tab_.SetTarget(tabY);
            }
            return Result::Idle;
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
                devices.setSpeakerVolume(80);
                devices.playStartupSfx();
            }
            if (!suffix_.active) {
                phase_   = Hold;
                started_ = now;
                devices.startWifiAp();
            }
            break;
        case Hold:
            return elapsed >= 1000 ? Result::Finished : Result::Idle;
    }
    return Result::Redraw;
}

bool Boot::draw(render::Canvas& c) const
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

}  // namespace ui
