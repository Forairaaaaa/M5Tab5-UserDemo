#include "boot.h"
#include <graphics/renderer.h>
#include <graphics/text.h>
#include <graphics/theme.h>
#include <views/home/presenter.h>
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
        case Enter: {
            constexpr uint32_t hold  = 1000;
            constexpr uint32_t start = hold - HomeEntrance::duration;
            if (elapsed >= hold) {
                _entrance = {};
                return {.finished = true};
            }
            if (_transition == Cut || elapsed < start - 80) return {};
            step.prepare    = _phase == Hold;
            _phase          = Enter;
            const auto next = elapsed > start ? elapsed - start : 0;
            step.redraw     = step.prepare || next != _elapsed;
            _elapsed        = next;
            return step;
        }
    }
    step.redraw = true;
    return step;
}

bool BootView::draw(render::Canvas& canvas, const HomePresenter* preview)
{
    if (preview) {
        const auto elapsed = _elapsed;
        if (!_entrance.draw(canvas, elapsed, [&](auto& body, auto) { return preview->draw(body); })) return false;
        if (elapsed && _entrance.ready()) {
            // Retreat in front of the arriving window, around the centre of the whole wordmark.
            if (elapsed >= 105) return true;
            const float t       = elapsed / 105.f;
            const float scale   = 1.f - .22f * t * t;
            const uint8_t alpha = std::lround(255 * (1.f - t * t * (3.f - 2.f * t)));
            const auto part     = [&](uint32_t id, const render::SurfaceView& image, int x, int y) {
                auto m = render::Matrix2D::Scale(scale, scale);
                m.tx   = 640 + (x - 640) * scale;
                m.ty   = 360 + (y - 360) * scale;
                return canvas.BlitTransform(id, image, m, render::SampleMode::kBilinear, 0, render::BlendMode::kSrcOver,
                                                alpha);
            };
            const auto gray = 255 - (255 - 0xcc) * alpha / 255;
            return part(100, assets::logo_tab, _tab_x, _tab_y) &&
                   part(102, assets::logo_suffix, _suffix_x, _suffix_y) &&
                   label(canvas, 103, 1220, 680, "V1.0", Montserrat24, gray * 0x010101);
        }
    }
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
