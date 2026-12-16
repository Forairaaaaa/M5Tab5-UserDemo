#pragma once

#include "view.h"
#include <views/panels/panel.h>

namespace tab5 {

class HomePresenter {
public:
    explicit HomePresenter(hal::HalBase& devices);
    bool input(const hal::Input& event);
    bool update(uint32_t now, std::time_t wall_time);
    bool draw(mcui::render::Canvas& canvas) const;

private:
    using Control = HomeView::Control;
    void activate(Control control, uint32_t now);
    void adjust(Control control, uint32_t now);
    void readSwitches(uint32_t now);
    void toggle(Control control, uint32_t now);

    hal::HalBase& devices_;
    HomeView view_;
    HomeState state_;
    Notices notices_;
    PanelPtr panel_;
    Control down_        = Control::None;
    bool initial_        = true;
    uint32_t sensors_at_ = 0, switches_at_ = 0, clock_at_ = 0;

    struct Feedback {
        uint32_t changed = 0;
        int kick         = 0;
        void start(uint32_t now, bool up, int& offset);
        bool step(uint32_t now, int& offset) const;
    };
    Feedback brightness_, volume_;

    struct Motion {
        float from = 0, to = 0;
        uint32_t start = 0;
        int duration   = 100;
        void target(int position, uint32_t now, int current);
        bool step(uint32_t now, int& value) const;
    };
    Motion x_, y_, size_{22, 22, 0, 300};
};

}  // namespace tab5
