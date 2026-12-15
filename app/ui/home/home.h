#pragma once

#include <ui/panels/panel.h>
#include <hal/devices.h>
#include <hal/input.h>
#include <mooncake_ui/core/hit_test.h>
#include <mooncake_ui/render/canvas.h>
#include <array>

namespace ui {

class Home {
public:
    explicit Home(hal::HalBase& devices);
    Home(const Home&)            = delete;
    Home& operator=(const Home&) = delete;
    bool input(const hal::Input& event);
    bool update(uint32_t now, std::time_t wall_time);
    bool draw(mcui::render::Canvas& canvas) const;

private:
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
    struct Readout {
        std::string text;
        uint32_t changed = 0;
        int kick         = 0;
        int offset       = 0;
        void feedback(uint32_t now, bool up);
        bool step(uint32_t now);
    };
    void adjust(Control control, uint32_t now);
    void readSwitches(uint32_t now);
    void toggle(Control control, uint32_t now);
    bool drawWifi(mcui::render::Canvas& canvas) const;
    Popup wifi_;
    Notices notices_;
    PanelPtr panel_;

    hal::HalBase& devices_;
    std::array<mcui::core::HitEntry, ControlCount - 1> buttons_{};
    mcui::core::HitRegistry hits_{buttons_.data(), buttons_.size()};
    Control down_ = None;
    Readout brightness_, volume_;
    std::string panel_ic_, time_, date_, temperature_, voltage_, current_;
    std::array<std::string, 3> axes_;
    bool charging_ = false;
    bool charge_enabled_, quick_charge_, ext_5v_, usb_5v_, external_antenna_, ext_port1_;
    bool usb_c_, usb_a_, headphone_;
    bool initial_        = true;
    uint32_t sensors_at_ = 0, switches_at_ = 0, clock_at_ = 0;

    struct Motion {
        float from = 0, to = 0;
        uint32_t start = 0;
        int duration   = 100;
        int value      = 0;
        void target(int position, uint32_t now);
        bool step(uint32_t now);
    };
    Motion x_, y_, size_{22, 22, 0, 300, 22};
};

}  // namespace ui
