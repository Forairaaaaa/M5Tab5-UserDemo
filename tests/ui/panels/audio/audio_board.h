#pragma once
#include "panel_test.h"
#include <cmath>

struct AudioBoard : PanelBoard {
    int captures       = 0;
    bool distinct      = false;
    float expectedGain = 80;
    void audioRecord(std::vector<int16_t>& out, uint16_t duration, float gain) override
    {
        if (duration != 4 || gain != expectedGain) std::abort();
        ++captures;
        out.clear();
        for (int i = 0; i < 192; ++i) {
            if (distinct)
                out.insert(out.end(), {16384, 8192, -16384, -24576});
            else
                out.insert(out.end(), 4, int16_t(32767 * std::sin(i * 3.14159265 / 48)));
        }
        out.push_back(0);  // incomplete frame
    }
    static bool trace(const Replay& r, int x, int y)
    {
        for (int j = y - 2; j <= y + 2; j++)
            if (r.pixels[j * 1280 + x] == (0x47f4)) return true;
        return false;
    }
};
