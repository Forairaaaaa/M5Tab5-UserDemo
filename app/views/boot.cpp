#include "boot.h"
#include <graphics/renderer.h>
#include <graphics/text.h>
#include <graphics/theme.h>
#include <views/home/presenter.h>
#include <assets/images.h>
#include <cmath>
#include <numbers>

namespace tab5 {

namespace {
constexpr int _tab_x    = TAB5_BOARD_TAB5X ? 497 : 504;
constexpr int _tab_y    = TAB5_BOARD_TAB5X ? 321 : 309;
constexpr int _suffix_x = TAB5_BOARD_TAB5X ? 667 : 692;
constexpr int _suffix_y = TAB5_BOARD_TAB5X ? 321 : 308;

constexpr uint32_t _suffix_start = 780;
constexpr uint32_t _enter_at     = 3010;
// Keep the original 400 ms suffix spring and its damping ratio.
constexpr float _omega = 2 * std::numbers::pi_v<float> / (0.4f / 1.2f);
constexpr mcui::core::SpringConfig _spring{_omega * _omega, 1.6f * _omega, 0.1f};

uint8_t opacity(uint32_t ms, uint32_t start, uint32_t duration)
{
    if (ms <= start) return 0;
    if (ms >= start + duration) return 255;
    const float t = float(ms - start) / duration;
    return std::lround(255 * t * t * (3.f - 2.f * t));
}

bool draw_part(render::Canvas& canvas, uint32_t id, const render::SurfaceView& image, int16_t x, int16_t y,
               uint8_t alpha)
{
    if (!alpha || x >= screen.width) return true;
    if (!canvas.BlitSurface(id, image, {x, y})) return false;
    return alpha == 255 ||
           canvas.FillRect(id + 1, {x, y, image.width, image.height}, render::Color::FromHex(0xffffff, 255 - alpha));
}

render::Rect logo_bounds()
{
    return {_tab_x, _suffix_y, int16_t(_suffix_x + assets::logo_suffix.width - _tab_x),
            int16_t(_tab_y + assets::logo_tab.height - _suffix_y)};
}

bool draw_logo(render::Canvas& canvas, render::Rect)
{
    return canvas.BlitSurface(100, assets::logo_tab, {_tab_x, _tab_y}) &&
           canvas.BlitSurface(102, assets::logo_suffix, {_suffix_x, _suffix_y});
}

bool draw_retreat(render::Canvas& canvas, HomeEntrance::Logo pose)
{
    const auto part = [&](uint32_t id, const render::SurfaceView& image, int x, int y) {
        auto m = render::Matrix2D::Scale(pose.scale, pose.scale);
        m.tx   = 640 + (x - 640) * pose.scale;
        m.ty   = 360 + (y - 360) * pose.scale;
        return canvas.BlitTransform(id, image, m, render::SampleMode::kBilinear, 0, render::BlendMode::kSrcOver,
                                    pose.alpha);
    };
    return part(100, assets::logo_tab, _tab_x, _tab_y) && part(102, assets::logo_suffix, _suffix_x, _suffix_y);
}
}  // namespace

BootView::Step BootView::update(uint32_t now)
{
    if (!_running) {
        _running = true;
        _started = now;
        _suffix.SnapTo(_suffix_x + 618);
        _suffix.SetTarget(_suffix_x);
        return {.redraw = true};
    }
    const auto elapsed = now - _started;
    Step step;
    if (elapsed > _suffix_start && _suffix.active) {
        const auto age = elapsed - _suffix_start;
        const auto x   = std::lround(_suffix.value);
        _suffix.Step(age - _suffix_elapsed, _spring);
        _suffix_elapsed  = age;
        const auto alpha = opacity(age, 0, 220);
        step.redraw      = std::lround(_suffix.value) != x || alpha != _suffix_opacity;
        _suffix_opacity  = alpha;
    }
    if (!_sound_played && _suffix.value < _suffix_x + 8) {
        _sound_played = step.playSound = true;
    }
    if (elapsed >= _enter_at + HomeEntrance::duration) {
        _entrance.release();
        step.finished = true;
        return step;
    }

    const auto next = opacity(elapsed, 200, 800);
    step.redraw |= next != _opacity;
    _opacity = next;
    // The first frame enabled the backlight. On device, use the entire logo
    // sequence to bake the entrance, including ticks without a redraw.
    if (!_prepared && (_transition == BakedWindow || (_transition == Window && elapsed >= _enter_at - 80))) {
        _prepared = step.prepare = step.redraw = true;
    }
    _entrance.prepareNext();
    if (elapsed > _enter_at) step.redraw |= _entrance.advance(elapsed - _enter_at);
    return step;
}

bool BootView::draw(render::Canvas& canvas, const HomePresenter* preview)
{
    if (preview) {
        if (!_entrance.draw(canvas, [&](auto& body, auto) { return preview->draw(body); })) return false;
        if (_transition == BakedWindow && !_entrance.elapsed()) {
            _entrance.prepareLogo(canvas, logo_bounds(), draw_logo);
        }
    }

    const auto elapsed = _entrance.elapsed();
    if (elapsed >= HomeEntrance::logoDuration) return true;
    auto alpha = _opacity;
    if (elapsed) {
        const HomeEntrance::Logo pose(elapsed);
        if (_transition == Window && !draw_retreat(canvas, pose)) return false;
        alpha = pose.alpha;
    } else {
        if (!draw_part(canvas, 100, assets::logo_tab, _tab_x, _tab_y, alpha) ||
            !draw_part(canvas, 102, assets::logo_suffix, std::lround(_suffix.value), _suffix_y, _suffix_opacity))
            return false;
    }
    const auto gray = 255 - (255 - 0xcc) * alpha / 255;
    return label(canvas, 104, 1220, 680, "V1.0", Montserrat24, gray * 0x010101);
}

}  // namespace tab5
