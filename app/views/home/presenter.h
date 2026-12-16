#pragma once

#include "view.h"
#include <graphics/backdrop.h>
#include <views/panels/panel.h>

namespace tab5 {

class HomePresenter {
public:
    explicit HomePresenter(hal::HalBase& devices);
    HomePresenter(hal::HalBase& devices, uint8_t volume);
    bool input(const hal::Input& event);
    bool update(uint32_t now, std::time_t wallTime);
    bool draw(mcui::render::Canvas& canvas) const;

private:
    using Control = HomeView::Control;

    void activate(Control control, uint32_t now);
    void adjust(Control control, uint32_t now);
    void read_switches(uint32_t now);
    void toggle(Control control, uint32_t now);

    hal::HalBase& _devices;
    HomeView _view;
    HomeState _state;
    Notices _notices;
    PanelPtr _panel;
    mutable Backdrop _backdrop;
    mcui::core::SpringState _depth;
    bool _frozen = false;
    mcui::render::Point _activation_point{};
    Control _panel_control       = Control::None;
    Control _pressed_control     = Control::None;
    bool _first_update           = true;
    bool _ap_requested           = false;
    uint32_t _last_sensor_update = 0;
    uint32_t _last_switch_update = 0;
    uint32_t _last_clock_update  = 0;

    struct Feedback {
        uint32_t changed = 0;
        int kick         = 0;
        void start(uint32_t now, bool up, int& offset);
        bool step(uint32_t now, int& offset) const;
    };

    Feedback _brightness_feedback;
    Feedback _volume_feedback;

    struct Motion {
        float from     = 0;
        float to       = 0;
        uint32_t start = 0;
        int duration   = 100;
        void target(int position, uint32_t now, int current);
        bool step(uint32_t now, int& value) const;
    };

    Motion _dot_x;
    Motion _dot_y;
    Motion _dot_size{22, 22, 0, 300};
};

}  // namespace tab5
