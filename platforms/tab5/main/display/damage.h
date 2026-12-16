#pragma once

#include <graphics/renderer.h>
#include <array>
#include <bit>
#include <cstring>

namespace tab5 {

// One bit per aligned tile. A column in landscape is a run of contiguous
// pixels in each of the corresponding portrait scan lines.
class Damage {
public:
    static constexpr int tile = 16;
    static_assert(screen.width % tile == 0 && screen.height % tile == 0 && screen.height / tile < 64);

    bool mark(mcui::render::Rect target)
    {
        if ((target.x | target.y | target.width | target.height) % tile) {
            return false;
        }
        const auto bits = ((uint64_t{1} << (target.width / tile)) - 1) << (target.x / tile);
        for (int row = target.y / tile; row < target.Bottom() / tile; ++row) {
            _rows[row] |= bits;
        }
        return true;
    }

    // The back buffer is one update behind. Copy only the tiles changed last
    // time that this frame didn't overwrite. A full-screen camera needs no copy.
    void restore(uint16_t* back, const uint16_t* front, const Damage& updated) const
    {
        for (size_t row = 0; row < _rows.size(); ++row) {
            auto missing = _rows[row] & ~updated._rows[row];
            while (missing) {
                const int first = std::countr_zero(missing);
                const int count = std::countr_one(missing >> first);
                for (int i = 0; i < tile; ++i) {
                    const size_t offset = (row * tile + i) * screen.height + first * tile;
                    std::memcpy(back + offset, front + offset, count * tile * sizeof(uint16_t));
                }
                missing &= ~((uint64_t{1} << (first + count)) - 1);
            }
        }
    }

private:
    std::array<uint64_t, screen.width / tile> _rows{};
};

}  // namespace tab5
