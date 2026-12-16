#pragma once

#include "snapshot.h"

namespace tab5 {

// Render one frozen home view throughout the entrance, including its last frame.
class HomeEntrance {
public:
    static constexpr uint32_t duration = 450;
    bool ready() const
    {
        return _home.ready() && _pixels;
    }

    bool draw(mcui::render::Canvas& canvas, uint32_t elapsed, const Snapshot::Paint& paint);

private:
    Snapshot _home;
    std::unique_ptr<uint16_t[]> _pixels;
    std::unique_ptr<uint16_t[]> _levels;
};

}  // namespace tab5
