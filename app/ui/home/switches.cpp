#include "home.h"
#include <ui/widgets/text.h>
#include <ui/widgets/theme.h>
#include <audio/tones.h>

namespace ui {
using namespace mcui::render;

void Home::readSwitches(uint32_t now)
{
    charge_enabled_   = devices_.getChargeEnable();
    quick_charge_     = devices_.getChargeQcEnable();
    ext_5v_           = devices_.getExt5vEnable();
    usb_5v_           = devices_.getUsb5vEnable();
    external_antenna_ = devices_.getExtAntennaEnable();
    ext_port1_        = TAB5_BOARD_TAB5X && devices_.getExtPort1PowerEnable();
    usb_c_            = devices_.usbCDetect();
    const auto detect = [&](bool& last, bool present, const char* name) {
        if (!initial_ && last != present) {
            notices_.show(std::string(name) + (present ? " connected" : " disconnected"), now);
            if (present)
                audio::play_melody({84, 88});
            else
                audio::play_melody({88, 84});
        }
        last = present;
    };
    detect(usb_a_, devices_.usbADetect(), "USB-A");
    detect(headphone_, devices_.headPhoneDetect(), "Headphone");
}

void Home::toggle(Control control, uint32_t now)
{
    using Board = hal::HalBase;
    audio::play_random_tone();
    auto power = [&](const char* name, auto read, auto write) {
        (devices_.*write)(!(devices_.*read)());
        notices_.show(std::string(name) + ((devices_.*read)() ? " enabled" : " disabled"), now);
    };
    switch (control) {
        case Charge:
            power("Battery charging", &Board::getChargeEnable, &Board::setChargeEnable);
            break;
        case QuickCharge:
            power("QC charging", &Board::getChargeQcEnable, &Board::setChargeQcEnable);
            break;
        case External5V:
            power("EXT 5V", &Board::getExt5vEnable, &Board::setExt5vEnable);
            break;
        case Usb5V:
            power("USB-A 5V", &Board::getUsb5vEnable, &Board::setUsb5vEnable);
            break;
#if TAB5_BOARD_TAB5X
        case Port1:
            power("Ext.Port1 power", &Board::getExtPort1PowerEnable, &Board::setExtPort1PowerEnable);
            break;
#endif
        case Antenna:
            devices_.setExtAntennaEnable(!devices_.getExtAntennaEnable());
            notices_.show(
                devices_.getExtAntennaEnable() ? "Switched to external antenna" : "Switched to internal antenna", now);
            [[fallthrough]];
        case Wifi:
            wifi_.open({centered(-309, -187, 60, 60), centered(34, -70, 602, 332), 0x483333, 0, true, false}, now);
            break;
        default:
            return;
    }
    readSwitches(now);
}

bool Home::drawWifi(Canvas& c) const
{
    if (!wifi_.draw(c, 100)) return false;
    if (wifi_.state() == Popup::Closed || wifi_.state() == Popup::Closing) return true;
    const auto box = wifi_.bounds();
    if (!c.PushClip({int16_t(box.x + 1), int16_t(box.y + 1), int16_t(box.width - 2), int16_t(box.height - 2)}))
        return false;
    const int x      = box.x + box.width / 2;
    const int y      = box.y + box.height / 2;
    const auto field = Color::FromHex(0x725151);
    bool ok          = label(c, 102, box.x + 33, y - 80, "Connect to:", Montserrat24, 0xffffff, Align::Left);
    ok &= label(c, 103, box.x + 33, y, "And open url:", Montserrat24, 0xffffff, Align::Left);
    ok &= c.RoundRect(104, {int16_t(x - 103), int16_t(y - 105), 379, 51}, 22, field);
    ok &= c.RoundRect(105, {int16_t(x - 64), int16_t(y - 25), 336, 51}, 22, field);
    ok &= c.RoundRect(106, {int16_t(x - 274), int16_t(y + 58), 547, 77}, 22, Color::FromHex(0x5a4141));
    ok &= label(c, 107, x + 87, y - 80, TAB5_BOARD_WIFI_AP_SSID, Montserrat24, 0xffffff);
    ok &= label(c, 108, x + 105, y, "http://192.168.4.1", Montserrat24, 0xffffff);
    if (external_antenna_) {
        ok &= label(c, 109, x, y + 83, "Using external antenna", theme::body, 0xffffff);
        ok &= label(c, 110, x, y + 109, "please make sure it's connected.", theme::body, 0xffffff);
    } else {
        ok &= label(c, 109, x, y + 96, "Using internal antenna.", theme::body, 0xffffff);
    }
    c.PopClip();
    return ok;
}
}  // namespace ui
