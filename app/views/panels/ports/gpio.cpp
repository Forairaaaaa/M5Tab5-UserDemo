#include <views/panels/panel.h>
#include <widgets/scroll.h>
#include <audio/tones.h>

namespace tab5 {

namespace {

using namespace mcui::render;

constexpr Rect _origin         = centered(413, -115, 75, 75);
constexpr Rect _panel_bounds[] = {centered(-438, 68, 273, 380), centered(183, -15, 520, 547)};
// Ext.Port1, then MBUS right and left columns, top to bottom.
constexpr std::array<uint8_t, 24> _gpio_pins = {49, 50, 0,  1,  54, 53, 18, 19, 5, 38, 7,  3,
                                                2,  47, 16, 17, 45, 52, 37, 6,  4, 48, 35, 51};

constexpr int _padding        = 24;
constexpr int _header         = 52;
constexpr int _gap            = 40;
constexpr int _bottom         = 12;
constexpr int _visible_rows[] = {5, 7};

constexpr int row_height(int group)
{
    return (_panel_bounds[group].height - _header - _bottom) / _visible_rows[group];
}

constexpr Rect list_area(int group)
{
    const auto box = _panel_bounds[group];
    return {box.x, int16_t(box.y + _header), box.width, int16_t(row_height(group) * _visible_rows[group])};
}

constexpr int height(int group)
{
    return row_height(group) * (group ? 9 : 6);
}

class GpioTestWindow final : public Panel {
public:
    GpioTestWindow(hal::HalBase& devices, Notices& notices, uint32_t now)
        : Panel(devices, notices, {_origin, _panel_bounds[0], Skeleton::Pins}, now, nullptr)
    {
    }

    ~GpioTestWindow() override
    {
        release();
    }

private:
    std::array<bool, _gpio_pins.size()> _pin_high{};
    bool _initialized   = false;
    int _offsets[2]     = {};
    int _active_group   = 0;
    int _initial_offset = 0;

    Rect secondaryDestination() const override
    {
        return _panel_bounds[1];
    }

    bool containsExtraArea(const hal::Input& event) const override
    {
        return inside(_popup.bounds(secondaryDestination()), event);
    }

    Point contentOffset(const hal::Input& event) const override
    {
        return _popup.offset(_panel_bounds[!inside(_popup.bounds(), event)]);
    }

    void onOpen(uint32_t, std::time_t) override
    {
        for (auto pin : _gpio_pins) {
            _devices.gpioReset(pin);
            _devices.gpioInitOutput(pin);
            _devices.gpioSetLevel(pin, false);
        }
        _initialized = true;
    }

    void release()
    {
        if (!_initialized) {
            return;
        }
        for (auto pin : _gpio_pins) {
            _devices.gpioReset(pin);
        }
        _initialized = false;
    }

    void onClose(uint32_t) override
    {
        release();
    }

    Rect row(int i) const
    {
        const int group = i >= 6;
        const auto list = list_area(group);
        const int width = list.width - 2 * _padding;
        const int col   = group ? (width - _gap) / 2 : width;
        const int x     = list.x + _padding + (i >= 6 && i < 15 ? col + _gap : 0);
        const int y     = list.y + (group ? (i - 6) % 9 : i) * row_height(group) - _offsets[group];
        return {int16_t(x), int16_t(y), int16_t(col), int16_t(row_height(group))};
    }

    static Rect button(Rect r)
    {
        return {int16_t(r.Right() - 120), int16_t(r.y + r.height / 2 - 26), 120, 52};
    }

    void onPress(const hal::Input& event) override
    {
        _active_group   = inside(_panel_bounds[1], event);
        _initial_offset = _offsets[_active_group];
    }

    void onDrag(const hal::Input& event) override
    {
        const auto list = list_area(_active_group);
        if (!inside(list, _press_start)) return;
        _offsets[_active_group] =
            std::clamp(_initial_offset + _press_start.y - event.y, 0, height(_active_group) - list.height);
    }

    void onClick(const hal::Input& event) override
    {
        const auto list = list_area(_active_group);
        if (!inside(list, _press_start) || !inside(list, event)) {
            return;
        }
        for (int i = _active_group ? 6 : 0; i < (_active_group ? 24 : 6); ++i) {
            auto hit = button(row(i));
            if (!inside(hit, event) || !inside(hit, _press_start)) {
                continue;
            }
            ensureStarted(event.timeMs);
            _pin_high[i] = !_pin_high[i];
            audio::play_tone_from_midi(_pin_high[i] ? 87 : 84);
            _devices.gpioSetLevel(_gpio_pins[i], _pin_high[i]);
            return;
        }
    }

    bool draw(Canvas& canvas) const override
    {
        return _popup.draw(
                   canvas, 205, [this](Canvas& body, Rect) { return draw_group(body, 1); }, _panel_bounds[1]) &&
               Panel::draw(canvas);
    }

    bool onDraw(Canvas& canvas) const override
    {
        return draw_group(canvas, 0);
    }

    bool draw_pin(Canvas& canvas, int i, Rect r) const
    {
        const int id    = 220 + i * 4;
        const bool high = _pin_high[i];
        const auto hit  = button(r);
        const bool held = pressed(hit.Intersect(list_area(i >= 6)));
        const int y     = hit.y + hit.height / 2;
        const Rect track{hit.x, int16_t(y - 22), hit.width, 44};
        const Rect thumb{int16_t(high ? track.Right() - 38 : track.x + 6), int16_t(y - 16), 32, 32};
        const uint32_t fill = high ? 0xff866e : 0x323c39;
        const uint32_t down = high ? 0xe47560 : 0x46534e;
        return label(canvas, id, r.x, y, "G" + std::to_string(_gpio_pins[i]), Montserrat24, 0xfafafa, Align::Left) &&
               canvas.RoundRect(id + 1, track, 22, Color::FromHex(held ? down : fill)) &&
               canvas.RoundRect(id + 2, thumb, 16, Color::FromHex(high ? 0x481b14 : 0x75d29c)) &&
               label(canvas, id + 3, track.x + (high ? 43 : 77), y, high ? "HIGH" : "LOW", Montserrat18,
                     high ? 0x361611 : 0xe1eee7);
    }

    bool draw_group(Canvas& canvas, int g) const
    {
        const auto box  = _panel_bounds[g];
        const auto list = list_area(g);
        const int begin = g ? 6 : 0, end = g ? 24 : 6;
        const int high     = std::count(_pin_high.begin() + begin, _pin_high.begin() + end, true);
        const int16_t left = box.x + _padding, right = box.Right() - _padding;
        const int16_t middle = box.x + box.width / 2;
        const auto rule      = Color::FromHex(0x434343);
        bool ok =
            label(canvas, 210 + g, left, box.y + 27, g ? "MBUS" : "Ext.Port1", theme::body, 0xfafafa, Align::Left);
        ok &= label(canvas, 214 + g, right, box.y + 27, std::to_string(high) + " HIGH", Montserrat16,
                    high ? 0xff9581 : 0xb2b2b2, Align::Right);
        ok &= canvas.Line(216 + g, {left, list.y}, {right, list.y}, 1, rule);
        if (g) {
            ok &= canvas.Line(218, {middle, int16_t(list.y + 12)}, {middle, int16_t(list.Bottom() - 12)}, 1, rule);
        }
        if (!pushClip(canvas, list)) return false;
        for (int i = begin; i < end; ++i) {
            const auto r = row(i);
            if (r.Intersects(list)) ok &= draw_pin(canvas, i, r);
        }
        canvas.PopClip();
        return ok && scrollbar(canvas, 212 + g, list, height(g), _offsets[g], cardRadius - _bottom);
    }
};

}  // namespace

PanelPtr gpioPanel(hal::HalBase& devices, Notices& notices, uint32_t now)
{
    return std::make_unique<GpioTestWindow>(devices, notices, now);
}

}  // namespace tab5
