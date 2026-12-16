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

constexpr int height(int group)
{
    return 56 + 81 * (group ? 8 : 5) + 62 + 24;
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
        const int x   = i < 6 ? 88 : i < 15 ? 832 : 584;
        const int top = i < 6 ? 294 + i * 81 : 128 + ((i - 6) % 9) * 81;
        return {int16_t(x), int16_t(top - _offsets[i >= 6]), 230, 62};
    }

    static Rect button(Rect r)
    {
        return {int16_t(r.x + 105), int16_t(r.y + 10), 114, 42};
    }

    void onPress(const hal::Input& event) override
    {
        _active_group   = inside(_panel_bounds[1], event);
        _initial_offset = _offsets[_active_group];
    }

    void onDrag(const hal::Input& event) override
    {
        _offsets[_active_group] = std::clamp(_initial_offset + _press_start.y - event.y, 0,
                                             height(_active_group) - _panel_bounds[_active_group].height);
    }

    void onClick(const hal::Input& event) override
    {
        if (!inside(_panel_bounds[_active_group], event)) {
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

    bool draw_group(Canvas& canvas, int g) const
    {
        bool ok  = true;
        auto box = _panel_bounds[g];
        if (!pushClip(canvas, {box.x, int16_t(box.y + 8), box.width, int16_t(box.height - 16)})) {
            return false;
        }
        ok &= label(canvas, 210 + g, box.x + box.width / 2, box.y + 26 - _offsets[g], g ? "MBUS" : "Ext.Port1",
                    Montserrat18, 0xd8d8d8);
        for (int i = g ? 6 : 0; i < (g ? 24 : 6); ++i) {
            auto r = row(i);
            if (r.Bottom() <= box.y || r.y >= box.Bottom()) {
                continue;
            }
            int id = 220 + i * 4;
            ok &= canvas.RoundRect(id, r, 18, Color::FromHex(0x383838));
            ok &=
                label(canvas, id + 1, r.x + 48, r.y + 31, "G" + std::to_string(_gpio_pins[i]), Montserrat28, 0xfafafa);
            ok &= canvas.RoundRect(id + 2, button(r), 16, Color::FromHex(_pin_high[i] ? 0xdd380d : 0x58b358));
            ok &= label(canvas, id + 3, r.x + 162, r.y + 31, _pin_high[i] ? "HIGH" : "LOW", theme::body, 0xffffff);
        }
        canvas.PopClip();
        ok &= scrollbar(canvas, 212 + g, box, height(g), _offsets[g], Popup::cornerRadius);
        return ok;
    }
};

}  // namespace

PanelPtr gpioPanel(hal::HalBase& devices, Notices& notices, uint32_t now)
{
    return std::make_unique<GpioTestWindow>(devices, notices, now);
}

}  // namespace tab5
