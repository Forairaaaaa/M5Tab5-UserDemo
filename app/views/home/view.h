#pragma once

#include <widgets/overlay.h>
#include <mooncake_ui/core/hit_test.h>
#include <array>
#include <string>

namespace tab5 {

struct HomeState {
    struct Readout {
        std::string text;
        int offset = 0;
    };
    Readout brightness, volume;
    std::string panel_ic, time, date, temperature, voltage, current;
    std::array<std::string, 3> axes;
    int dot_x = 0, dot_y = 0, diameter = 22;
    bool charging = false, charge_enabled = false, quick_charge = false;
    bool ext_5v = false, usb_5v = false, external_antenna = false, ext_port1 = false;
    bool usb_c = false, usb_a = false, headphone = false;
    Popup wifi;
};

class HomeView {
public:
    enum Control : uint32_t {
        None,
        Brighter,
        Dimmer,
        Louder,
        Quieter,
        Charge,
        QuickCharge,
        External5V,
        Usb5V,
        Antenna,
        Port1,
        Wifi,
        Rtc,
        Off,
        Touch,
        Shake,
        Alarm,
        Sd,
        I2c,
        Gpio,
        Serial,
        Mic,
        Headphone,
        Music,
        Camera,
        ControlCount
    };

    HomeView();
    HomeView(const HomeView&)            = delete;
    HomeView& operator=(const HomeView&) = delete;
    Control hit(mcui::render::Point point) const;
    bool draw(mcui::render::Canvas& canvas, const HomeState& state) const;
    static constexpr PopupStyle wifi_style{
        centered(-309, -187, 60, 60), centered(34, -70, 602, 332), 0x483333, 0, true, false};

private:
    std::array<mcui::core::HitEntry, ControlCount - 1> buttons_{};
    mcui::core::HitRegistry hits_{buttons_.data(), buttons_.size()};
};

}  // namespace tab5
