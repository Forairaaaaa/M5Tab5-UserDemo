#include "stage.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace tab5::magic {
namespace {
using namespace render;
constexpr int stride = screen.width;

uint16_t color(uint32_t rgb, int alpha)
{
    const auto r = ((rgb >> 16) * alpha) >> 11;
    const auto g = (((rgb >> 8) & 255) * alpha) >> 10;
    const auto b = ((rgb & 255) * alpha) >> 11;
    return (r << 11) | (g << 5) | b;
}

void edge(uint16_t& pixel, uint16_t fill, int coverage)
{
    constexpr uint32_t mask = 0x07e0f81f;
    const uint32_t a        = (pixel | (uint32_t(pixel) << 16)) & mask;
    const uint32_t b        = (fill | (uint32_t(fill) << 16)) & mask;
    const uint32_t mixed    = (a + (((b - a) * coverage) >> 5)) & mask;
    pixel                   = mixed | (mixed >> 16);
}
}  // namespace

void Stage::begin(float slope)
{
    _pixels.resize(screen.Area());
    _tiles.fill(0);
    _slope = slope;
    ++_revision;
}

void Stage::cover(int x0, int y0, int x1, int y1)
{
    const int first     = x0 / tileWidth;
    const int last      = (x1 - 1) / tileWidth;
    const uint16_t bits = ((2u << last) - 1) ^ ((1u << first) - 1);
    for (int row = y0 / tileHeight; row * tileHeight < y1; ++row) {
        int clear = bits & ~_tiles[row];
        _tiles[row] |= bits;
        while (clear) {
            const int col = __builtin_ctz(clear);
            auto p        = _pixels.data() + row * tileHeight * stride + col * tileWidth;
            for (int i = 0; i < tileHeight; ++i) std::memset(p + i * stride, 0, tileWidth * 2);
            clear &= clear - 1;
        }
    }
}

void Stage::bar(float x, float y, float w, float h, uint32_t rgb, int alpha)
{
    const int start   = std::max(0, int(x - w * .5f + .5f));
    const int end     = std::min(stride, int(x + w * .5f + .5f));
    const auto fill   = color(rgb, 255);
    const int opacity = (alpha + 4) / 8;
    const int height  = std::max(1, int(h + .5f));
    // Split a tilted line at tile boundaries to keep its damage local.
    for (int left = start; left < end;) {
        const int right = std::min(end, (left / tileWidth + 1) * tileWidth);
        float top       = y - height * .5f + (left + .5f - 640) * _slope;
        const float far = top + (right - left) * _slope;
        const int y0    = std::max(0, int(std::min(top, far)) - 1);
        const int y1    = std::min<int>(screen.height, int(std::max(top, far)) + height + 2);
        if (y1 > y0) cover(left, y0, right, y1);
        for (; left < right; ++left, top += _slope) {
            const int row = int(top);
            if (top < 0 || row + height >= screen.height) continue;
            const int sub = int((top - row) * 32);
            auto p        = _pixels.data() + row * stride + left;
            edge(*p, fill, ((32 - sub) * opacity) >> 5);
            for (int j = 1; j < height; ++j) {
                if (opacity == 32)
                    p[j * stride] = fill;
                else
                    edge(p[j * stride], fill, opacity);
            }
            edge(p[height * stride], fill, (sub * opacity) >> 5);
        }
    }
}

void Stage::hold(float x0, float y0, float w0, float x1, float y1, float w1, bool held, int fade)
{
    if (y1 - y0 < 1) return;
    // Upper and lower cross sections lie in the same tilted plane.
    float x[] = {x0 - w0 / 2, x0 + w0 / 2, x1 + w1 / 2, x1 - w1 / 2};
    float y[] = {y0, y0, y1, y1};
    for (int i = 0; i < 4; ++i) y[i] += (x[i] - 640) * _slope;
    const int top    = std::max(0, int(*std::min_element(y, y + 4)));
    const int bottom = std::min<int>(screen.height, 1 + int(*std::max_element(y, y + 4)));
    const int first  = std::max(0, int(std::min(x[0], x[3])) - 1);
    const int last   = std::min(stride, int(std::max(x[1], x[2])) + 2);
    if (top >= bottom || first >= last) return;
    cover(first, top, last, bottom);
    constexpr uint32_t blue = 0x63d7ff;
    const auto border       = color(blue, fade);
    for (int row = top; row < bottom; ++row) {
        float a = last, b = first;
        for (int i = 0, j = 3; i < 4; j = i++) {
            if ((y[i] <= row + .5f) == (y[j] <= row + .5f)) continue;
            const float u = x[i] + (x[j] - x[i]) * (row + .5f - y[i]) / (y[j] - y[i]);
            a             = std::min(a, u);
            b             = std::max(b, u);
        }
        a = std::max(0.f, a);
        b = std::min(float(stride - 1), b);
        if (b - a < 2) continue;
        const int left = int(a), right = int(b);
        auto p          = _pixels.data() + stride * row;
        const int level = (held ? 90 : 44) + (held ? 106 : 62) * (row - top) / (bottom - top);
        std::fill(p + left + 1, p + right, color(blue, level * fade / 255));
        edge(p[left], border, int((left + 1 - a) * 32));
        edge(p[right], border, int((b - right) * 32));
        p[left + 1] = p[right - 1] = border;
    }
}

bool Stage::submit(Canvas& canvas) const
{
    for (int row = 0; row < rows; ++row) {
        for (int x = 0; x < columns;) {
            if (!(_tiles[row] & (1 << x))) {
                ++x;
                continue;
            }
            const int first = x;
            while (x < columns && (_tiles[row] & (1 << x))) ++x;
            const Point pos{int16_t(first * tileWidth), int16_t(row * tileHeight)};
            const auto src = SurfaceView::FromRgb565(_pixels.data() + pos.y * stride + pos.x, (x - first) * tileWidth,
                                                     tileHeight, stride);
            if (!canvas.BlitSurface(2000 + row * columns + first, src, pos, _revision)) return false;
        }
    }
    return true;
}
}  // namespace tab5::magic
