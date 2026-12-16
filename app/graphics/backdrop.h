#pragma once

#include "snapshot.h"

namespace tab5 {

// One frozen home screen for an entire sequence of opens, reversals and closes.
class Backdrop {
public:
    bool draw(mcui::render::Canvas& canvas, float progress, const Snapshot::Paint& paint);

private:
    void compose(const uint16_t* source, float progress);

    Snapshot _home;
    std::unique_ptr<float[]> _scratch;
    std::unique_ptr<uint16_t[]> _frame;
    int _step         = -1;
    uint32_t _version = 0;
};

}  // namespace tab5
