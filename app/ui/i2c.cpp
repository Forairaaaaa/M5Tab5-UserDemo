#include "panel.h"
#include <apps/utils/audio/audio.h>
#include <apps/utils/ui/format.h>
#include <assets/images.h>
#include <bitset>

namespace ui {
namespace {
using namespace mcui::render;
constexpr Rect external{123, 190, 122, 52}, internal{323, 190, 122, 52}, power{41, 188, 62, 55};
constexpr Rect source = TAB5_BOARD_TAB5X ? centered(-598, 180, 75, 75) : centered(-505, 229, 75, 75);
class Scanner final : public Panel {
public:
    Scanner(hal::HalBase& b, Notices& n, uint32_t now)
        : Panel(b, n, {source, centered(-356, -12, 512, 356), 0x1a1a1a}, now, nullptr)
    {
        devices_.initPortAI2c();
    }
    ~Scanner() override
    {
        release();
    }

private:
    bool active_ = true, internal_ = true, powered_ = false, refresh_ = true;
    uint32_t last_ = 0;
    std::bitset<128> present_;
    void release()
    {
        if (active_) devices_.deinitPortAI2c();
        active_ = false;
    }
    void closing(uint32_t) override
    {
        release();
    }
    void opened(uint32_t now, std::time_t) override
    {
        tick(now);
    }
    bool tick(uint32_t now) override
    {
        bool powered = devices_.getExt5vEnable();
        if (!internal_ && powered != powered_) refresh_ = true;
        powered_ = powered;
        if (!refresh_ && now - last_ < 300) return false;
        last_    = now;
        refresh_ = false;
        present_.reset();
        if (internal_ || powered_)
            for (uint8_t address : devices_.i2cScan(internal_)) {
                if (address < present_.size()) present_[address] = true;
            }
        return true;
    }
    void click(const hal::Input& e) override
    {
        auto hit = [&](Rect box) { return inside(box, start_) && inside(box, e); };
        if (hit(internal) || hit(external)) {
            internal_ = hit(internal);
            audio::play_tone_from_midi(internal_ ? 87 : 84);
        } else if (!internal_ && hit(power)) {
            devices_.setExt5vEnable(!devices_.getExt5vEnable());
            bool on = devices_.getExt5vEnable();
            audio::play_tone_from_midi(on ? 87 : 84);
            notices_.show(on ? "EXT 5V enabled" : "EXT 5V disabled", e.time_ms);
        } else
            return;
        refresh_ = true;
    }
    bool content(Canvas& c) const override
    {
        bool ok =
            c.BlitSurface(210, internal_ ? assets::internal_i2c_dev_chart : assets::porta_i2c_dev_chart, {34, 181});
        if (!internal_ && powered_) ok &= c.BlitSurface(211, assets::porta_i2c_ext5v_on, {power.x, power.y});
        for (int a = 0; a < 128; ++a)
            if (present_[a])
                ok &= label(c, 220 + a, 106 + 27 * (a % 16), 306 + 27 * (a / 16), format_address(a), Montserrat16,
                            0x352b2a);
        return ok;
    }
};
}  // namespace
PanelPtr i2cPanel(hal::HalBase& b, Notices& n, uint32_t now)
{
    return std::make_unique<Scanner>(b, n, now);
}
}  // namespace ui
