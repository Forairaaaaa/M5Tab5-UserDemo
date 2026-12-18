#pragma once

#include <graphics/renderer.h>
#include <array>
#include <vector>

namespace tab5::magic {

struct Paper {
    uint32_t face, fold;
};

// Projected notes use only straight edges. Resolve their coverage once
// in RGB565 instead of sampling transformed textures on every LCD strip.
class Stage {
public:
    enum Shape { Key, Strike };
    void begin(float slope, float y, int span, int pulse);
    void stamp(Shape shape, float x, float y, float w, float h, Paper paper, int fade = 255);
    void hold(float x0, float y0, float w0, float x1, float y1, float w1, Paper paper, int fade);
    bool submit(render::Canvas& canvas) const;

private:
    static constexpr int tileWidth = 80, tileHeight = 16;
    static constexpr int columns = screen.width / tileWidth;
    static constexpr int rows    = screen.height / tileHeight;
    static_assert(columns <= 16 && columns * tileWidth == screen.width && rows * tileHeight == screen.height);
    void cover(int x0, int y0, int x1, int y1);
    std::array<uint16_t, rows> _tiles{}, _lineOnly{};
    std::vector<uint16_t> _pixels;
    uint32_t _revision = 0, _lineRevision = 0;
    float _slope = 0, _lineY = -1;
};

}  // namespace tab5::magic
