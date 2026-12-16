#include <views/panels/panel.h>
#include "waveform.h"

namespace tab5 {
namespace {
using namespace mcui::render;
using Board = hal::HalBase;
constexpr PopupStyle dual{centered(-154, -318, 75, 75), centered(-215, -217, 670, 171)};
constexpr PopupStyle headset{centered(-310, 301, 75, 75), centered(-289, 130, 403, 208)};

class Mic final : public Panel {
public:
    Mic(Board& b, Notices& n, uint32_t now, bool hp)
        : Panel(b, n, hp ? headset : dual, now, nullptr),
          hp_(hp),
          button_(hp ? centered(-155, 104, 72, 72) : centered(52, -217, 72, 72))
    {
    }

private:
    bool hp_, connected_ = false;
    Rect button_;
    uint32_t now_ = 0;
    Wave first_, right_;
    std::vector<int16_t> samples_;
    Board::MicTestState_t state_ = Board::MIC_TEST_IDLE;
    Board::MicTestState_t state() const
    {
        return hp_ ? devices_.getHeadphoneMicRecordTestState() : devices_.getDualMicRecordTestState();
    }
    void opened(uint32_t now, std::time_t) override
    {
        tick(now);
    }
    bool tick(uint32_t now) override
    {
        state_ = state();
        now_   = now;
        if (hp_) connected_ = devices_.headPhoneDetect();
        devices_.audioRecord(samples_, 4);
        first_.append(samples_, hp_ ? 3 : 0);
        if (!hp_) right_.append(samples_, 2);
        return true;
    }
    void click(const hal::Input& e) override
    {
        if (!inside(button_, e) || !inside(button_, start_) || state() != Board::MIC_TEST_IDLE) return;
        if (hp_)
            devices_.startHeadphoneMicRecordTest();
        else
            devices_.startDualMicRecordTest();
        state_ = state();
    }
    bool content(Canvas& c) const override
    {
        bool ok;
        if (hp_) {
            ok = first_.draw(c, 300, 296, 464);
            ok &= label(c, 210, 351, 560, connected_ ? "Headphone Connected" : "Headphone Disconnected", Montserrat18,
                        connected_ ? 0x2fc57b : 0xd04848);
        } else {
            ok = first_.draw(c, 300, 236, 143);
            ok &= right_.draw(c, 600, 505, 143);
        }
        bool idle      = state_ == Board::MIC_TEST_IDLE;
        bool recording = state_ == Board::MIC_TEST_RECORDING;
        auto color     = idle ? 0xd04848 : recording ? 0xe17822 : 0x32cc72;
        const int x = button_.x + 36, y = button_.y + 36;
        ok &= c.RoundRect(211, button_, 36, Color::FromHex(color), 4, Color::FromHex(0x383838));
        ok &= label(c, 212, x, y - (idle ? 9 : 0), idle || recording ? "REC" : "PLAY", Montserrat16, 0xf4f3f3);
        if (idle)
            ok &= label(c, 213, x, y + 9, "3S", Montserrat16, 0xf4f3f3);
        else
            ok &= busyRing(c, 214, x, y, 38, 3, now_, color);
        return ok;
    }
};
}  // namespace
PanelPtr micPanel(hal::HalBase& b, Notices& n, uint32_t now, bool hp)
{
    return std::make_unique<Mic>(b, n, now, hp);
}
}  // namespace tab5
