#include "boot.h"
#include <graphics/renderer.h>
#include <graphics/text.h>
#include <graphics/theme.h>
#include <assets/images.h>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace tab5 {

namespace {
constexpr int _tab_x    = TAB5_BOARD_TAB5X ? 497 : 504;
constexpr int _tab_y    = TAB5_BOARD_TAB5X ? 321 : 309;
constexpr int _suffix_x = TAB5_BOARD_TAB5X ? 667 : 692;
constexpr int _suffix_y = TAB5_BOARD_TAB5X ? 321 : 308;

// Original boot timings with damping ratio 0.8.
constexpr mcui::core::SpringConfig spring(float seconds)
{
    const float omega = 2 * std::numbers::pi_v<float> / (seconds * 1.2f);
    return {omega * omega, 1.6f * omega, 0.1f};
}
}  // namespace

BootView::Step BootView::update(uint32_t now)
{
    const auto elapsed = now - _started;
    const auto delta   = now - _last;
    _last              = now;
    Step step;
    switch (_phase) {
        case Start:
            _phase   = Delay;
            _started = now;
            _tab.SnapTo(785);
            _suffix.SnapTo(_suffix_x + 618);
            return {.redraw = true};
        case Delay:
            if (elapsed >= 400) {
                _phase   = Tab;
                _started = now;
                _tab.SetTarget(_tab_y);
            }
            return {};
        case Tab:
            _tab.Step(delta, spring(0.6f));
            _fade = 255 - 255 * std::min<uint32_t>(elapsed, 600) / 600;
            if (!_tab.active) {
                _phase = Suffix;
                _fade  = 0;
                _suffix.SetTarget(_suffix_x);
            }
            break;
        case Suffix:
            _suffix.Step(delta, spring(0.4f));
            if (!_suffix_arrived && _suffix.value < _suffix_x + 8) {
                _suffix_arrived    = true;
                step.suffixArrived = true;
            }
            if (!_suffix.active) {
                _phase       = Hold;
                _started     = now;
                step.settled = true;
            }
            break;
        case Hold:
            return {.finished = elapsed >= 1000};
    }
    step.redraw = true;
    return step;
}

bool BootView::draw(render::Canvas& canvas) const
{
    const int16_t y = std::lround(_tab.value);
    const int16_t x = std::lround(_suffix.value);
    if (y < screen.height) {
        if (!canvas.BlitSurface(100, assets::logo_tab, {_tab_x, y})) {
            return false;
        }
        if (_fade && !canvas.FillRect(101, {_tab_x, y, assets::logo_tab.width, assets::logo_tab.height},
                                      render::Color::FromHex(0xffffff, _fade))) {
            return false;
        }
    }
    if (x < screen.width && !canvas.BlitSurface(102, assets::logo_suffix, {x, _suffix_y})) {
        return false;
    }
    return label(canvas, 103, 1220, 680, "V1.0", Montserrat24, 0xcccccc);
}

}  // namespace tab5
