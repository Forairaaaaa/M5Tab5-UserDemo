#include <views/panels/panel.h>
#include <widgets/scroll.h>
#include <audio/tones.h>

namespace tab5 {
namespace {
using namespace mcui::render;
constexpr Rect origin  = centered(413, -115, 75, 75);
constexpr Rect boxes[] = {centered(-438, 68, 273, 380), centered(183, -15, 520, 547)};
// Ext.Port1, then MBUS right and left columns, top to bottom.
constexpr std::array<uint8_t, 24> pins = {49, 50, 0,  1,  54, 53, 18, 19, 5, 38, 7,  3,
                                          2,  47, 16, 17, 45, 52, 37, 6,  4, 48, 35, 51};
constexpr int height(int group)
{
    return 56 + 81 * (group ? 8 : 5) + 62 + 24;
}

class Gpio final : public Panel {
public:
    Gpio(hal::HalBase& b, Notices& n, uint32_t now) : Panel(b, n, {origin, boxes[0]}, now, nullptr)
    {
        mbus_.open({origin, boxes[1]}, now);
    }
    ~Gpio() override
    {
        release();
    }
    bool update(uint32_t now, std::time_t wall) override
    {
        bool changed = Panel::update(now, wall);
        return mbus_.update(now) || changed;
    }

private:
    Popup mbus_;
    std::array<bool, pins.size()> high_{};
    bool initialized_ = false;
    int offsets_[2] = {}, group_ = 0, initial_ = 0;
    bool additionalBody(const hal::Input& e) const override
    {
        return inside(boxes[1], e);
    }
    void opened(uint32_t, std::time_t) override
    {
        for (auto pin : pins) {
            devices_.gpioReset(pin);
            devices_.gpioInitOutput(pin);
            devices_.gpioSetLevel(pin, false);
        }
        initialized_ = true;
    }
    void release()
    {
        if (!initialized_) return;
        for (auto pin : pins) devices_.gpioReset(pin);
        initialized_ = false;
    }
    void closing(uint32_t now) override
    {
        release();
        mbus_.close(now);
    }
    Rect row(int i) const
    {
        const int x   = i < 6 ? 88 : i < 15 ? 832 : 584;
        const int top = i < 6 ? 294 + i * 81 : 128 + ((i - 6) % 9) * 81;
        return {int16_t(x), int16_t(top - offsets_[i >= 6]), 230, 62};
    }
    static Rect button(Rect r)
    {
        return {int16_t(r.x + 105), int16_t(r.y + 10), 114, 42};
    }
    void press(const hal::Input& e) override
    {
        group_   = inside(boxes[1], e);
        initial_ = offsets_[group_];
    }
    void drag(const hal::Input& e) override
    {
        offsets_[group_] = std::clamp(initial_ + start_.y - e.y, 0, height(group_) - boxes[group_].height);
    }
    void click(const hal::Input& e) override
    {
        if (!inside(boxes[group_], e)) return;
        for (int i = group_ ? 6 : 0; i < (group_ ? 24 : 6); ++i) {
            auto hit = button(row(i));
            if (!inside(hit, e) || !inside(hit, start_)) continue;
            high_[i] = !high_[i];
            audio::play_tone_from_midi(high_[i] ? 87 : 84);
            devices_.gpioSetLevel(pins[i], high_[i]);
            return;
        }
    }
    bool draw(Canvas& c) const override
    {
        return mbus_.draw(c, 205) && Panel::draw(c);
    }
    bool content(Canvas& c) const override
    {
        bool ok = true;
        for (int g = 0; g < 2; ++g) {
            auto box = boxes[g];
            if (!c.PushClip({box.x, int16_t(box.y + 4), box.width, int16_t(box.height - 8)})) return false;
            ok &= label(c, 210 + g, box.x + box.width / 2, box.y + 26 - offsets_[g], g ? "MBUS" : "Ext.Port1",
                        Montserrat18, 0xd8d8d8);
            for (int i = g ? 6 : 0; i < (g ? 24 : 6); ++i) {
                auto r = row(i);
                if (r.Bottom() <= box.y || r.y >= box.Bottom()) continue;
                int id = 220 + i * 4;
                ok &= c.RoundRect(id, r, 18, Color::FromHex(0x383838));
                ok &= label(c, id + 1, r.x + 48, r.y + 31, "G" + std::to_string(pins[i]), Montserrat28, 0xfafafa);
                ok &= c.RoundRect(id + 2, button(r), 16, Color::FromHex(high_[i] ? 0xdd380d : 0x58b358));
                ok &= label(c, id + 3, r.x + 162, r.y + 31, high_[i] ? "HIGH" : "LOW", theme::body, 0xffffff);
            }
            c.PopClip();
            ok &= scrollbar(c, 212 + g, box, height(g), offsets_[g]);
        }
        return ok;
    }
};
}  // namespace
PanelPtr gpioPanel(hal::HalBase& b, Notices& n, uint32_t now)
{
    return std::make_unique<Gpio>(b, n, now);
}
}  // namespace tab5
