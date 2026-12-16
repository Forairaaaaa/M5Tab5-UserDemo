#include "presenter.h"
#include <audio/tones.h>

namespace tab5 {
using enum HomeView::Control;

void HomePresenter::readSwitches(uint32_t now)
{
    state_.charge_enabled   = devices_.getChargeEnable();
    state_.quick_charge     = devices_.getChargeQcEnable();
    state_.ext_5v           = devices_.getExt5vEnable();
    state_.usb_5v           = devices_.getUsb5vEnable();
    state_.external_antenna = devices_.getExtAntennaEnable();
    state_.ext_port1        = TAB5_BOARD_TAB5X && devices_.getExtPort1PowerEnable();
    state_.usb_c            = devices_.usbCDetect();
    const auto detect       = [&](bool& last, bool present, const char* name) {
        if (!initial_ && last != present) {
            notices_.show(std::string(name) + (present ? " connected" : " disconnected"), now);
            if (present)
                audio::play_melody({84, 88});
            else
                audio::play_melody({88, 84});
        }
        last = present;
    };
    detect(state_.usb_a, devices_.usbADetect(), "USB-A");
    detect(state_.headphone, devices_.headPhoneDetect(), "Headphone");
}

void HomePresenter::toggle(Control control, uint32_t now)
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
            state_.wifi.open(HomeView::wifi_style, now);
            break;
        default:
            return;
    }
    readSwitches(now);
}

}  // namespace tab5
