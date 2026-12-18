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

// Bake the two faces as column spans. Heights are in 1/1024 of the
// original shape, so scaling and rolling a note need no polygon clipping.
struct Column {
    int16_t top, fold, bottom;
};
constexpr auto profiles = [] {
    std::array<std::array<Column, 512>, 2> shapes{};
    for (int i = 0; i < 512; ++i) {
        float u               = (i + .5f) / 512;
        auto height           = [](float t) { return int16_t(1024 * (std::clamp(t, 0.f, 1.f) - .5f)); };
        const auto top        = height(1 - 10 * u);
        const auto bottom     = height(10 * (1 - u));
        shapes[Stage::Key][i] = {top, std::clamp(height((.9f - u) * 2.5f), top, bottom), bottom};
        // The same crease opens out into a diamond at the judgement line.
        const float a            = std::min(u / .58f, (1 - u) / .42f);
        const float b            = std::min(u / .42f, (1 - u) / .58f);
        shapes[Stage::Strike][i] = {int16_t(-512 * a), 0, int16_t(512 * b)};
    }
    return shapes;
}();

// Vertical span in 1/32 px units, including partial coverage at both ends.
void column(uint16_t* dst, int a, int b, uint16_t fill)
{
    if (b <= a) return;
    dst += (a >> 5) * stride;
    if ((a >> 5) == (b >> 5)) {
        edge(*dst, fill, b - a);
        return;
    }
    edge(*dst, fill, 32 - (a & 31));
    for (int n = (b >> 5) - (a >> 5) - 1; n > 0; --n) {
        dst += stride;
        *dst = fill;
    }
    if (b & 31) edge(dst[stride], fill, b & 31);
}
}  // namespace

void Stage::begin(float slope, float y, int span, int pulse)
{
    _pixels.resize(screen.Area());
    ++_revision;
    // A settled line survives between frames. Retain only tiles that
    // were untouched by notes or feedback since the last draw.
    const bool steady = span == stride && !pulse;
    if (!steady || slope != _slope || y != _lineY) {
        _lineOnly.fill(0);
        _lineRevision = _revision;
    }
    _slope          = slope;
    _lineY          = steady ? y : -1;
    _tiles          = _lineOnly;
    const auto fill = color(0xf4f0e8, 255 - pulse / 2);
    const int h     = 3 + pulse / 48;
    const int end   = (stride + span) / 2;
    for (int x = (stride - span) / 2; x < end;) {
        const int right = std::min(end, (x / tileWidth + 1) * tileWidth);
        float top       = y - h * .5f + (x + .5f - 640) * slope;
        const float far = top + (right - x) * slope;
        const int y0 = int(std::min(top, far)), y1 = int(std::max(top, far)) + h + 1;
        const int bit = 1 << (x / tileWidth);
        bool cached   = true;
        for (int row = y0 / tileHeight; row * tileHeight < y1; ++row) cached &= bool(_lineOnly[row] & bit);
        if (cached) {
            x = right;
            continue;
        }
        // Rebuild the entire short segment if it straddles a dirty tile.
        for (int row = y0 / tileHeight; row * tileHeight < y1; ++row) _tiles[row] &= ~bit;
        cover(x, y0, right, y1);
        for (; x < right; ++x, top += slope) {
            const int a = int(top * 32);
            column(_pixels.data() + x, a, a + h * 32, fill);
        }
    }
    _lineOnly = _tiles;
}

void Stage::cover(int x0, int y0, int x1, int y1)
{
    const int first     = x0 / tileWidth;
    const int last      = (x1 - 1) / tileWidth;
    const uint16_t bits = ((2u << last) - 1) ^ ((1u << first) - 1);
    for (int row = y0 / tileHeight; row * tileHeight < y1; ++row) {
        int clear = bits & ~_tiles[row];
        _tiles[row] |= bits;
        _lineOnly[row] &= ~bits;
        while (clear) {
            const int col = __builtin_ctz(clear);
            auto p        = _pixels.data() + row * tileHeight * stride + col * tileWidth;
            for (int i = 0; i < tileHeight; ++i) std::memset(p + i * stride, 0, tileWidth * 2);
            clear &= clear - 1;
        }
    }
}

void Stage::stamp(Shape shape, float x, float y, float w, float h, Paper paper, int fade)
{
    const int width = std::max(1, int(w + .5f));
    const int left  = int(std::floor(x - width * .5f + .5f));
    const int first = std::max(0, left), last = std::min(stride, left + width);
    if (first >= last) return;
    const float base = y + (first + .5f - 640) * _slope;
    const float far  = base + (last - first) * _slope;
    const int top    = std::max(0, int(std::min(base, far) - h / 2) - 1);
    const int bottom = std::min<int>(screen.height, int(std::max(base, far) + h / 2) + 2);
    if (top >= bottom) return;
    cover(first, top, last, bottom);
    const auto face = color(paper.face, fade), fold = color(paper.fold, fade);
    const int step   = (512 << 12) / width;
    int u            = (first - left) * step + step / 2;
    const int height = int(h * 32);
    int center = int(base * 65536), roll = int(_slope * 65536);
    for (int i = first; i < last; ++i, u += step, center += roll) {
        const auto& slice = profiles[shape][u >> 12];
        auto at     = [&](int t) { return std::clamp((center >> 11) + ((height * t) >> 10), 0, screen.height * 32); };
        const int a = at(slice.top), b = at(slice.fold), c = at(slice.bottom);
        auto dst = _pixels.data() + i;
        // Underpaint the shared edge once, so the background cannot
        // leak through the two fractional spans at the crease.
        column(dst, a, a < b ? std::min(c, (b + 31) & ~31) : b, face);
        column(dst, b, c, fold);
    }
}

void Stage::hold(float x0, float y0, float w0, float x1, float y1, float w1, Paper paper, int fade)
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
    float step[4]{};
    for (int i = 0, j = 3; i < 4; j = i++) {
        if (y[j] != y[i]) step[i] = (x[j] - x[i]) / (y[j] - y[i]);
    }
    const auto face = color(paper.face, fade), fold = color(paper.fold, fade);
    // Across the long diagonal of the ribbon, the two panels meet at
    // exactly the same subpixel position on every scanline.
    const float dx = (x[2] - x[0]) / std::max(1.f, y[2] - y[0]);
    for (int row = top; row < bottom; ++row) {
        float a = last, b = first;
        for (int i = 0, j = 3; i < 4; j = i++) {
            if ((y[i] <= row + .5f) == (y[j] <= row + .5f)) continue;
            const float u = x[i] + step[i] * (row + .5f - y[i]);
            a             = std::min(a, u);
            b             = std::max(b, u);
        }
        a = std::max(0.f, a);
        b = std::min(float(stride - 1), b);
        if (b - a < 2) continue;
        const int left = int(a), right = int(b);
        cover(left, row, right + 1, row + 1);
        auto p             = _pixels.data() + stride * row;
        const float crease = std::clamp(x[0] + (row + .5f - y[0]) * dx, float(left + 1), float(right));
        const int mid      = int(crease);
        std::fill(p + left + 1, p + mid, face);
        std::fill(p + mid, p + right, fold);
        if (mid < right) edge(p[mid], face, int((crease - mid) * 32));
        edge(p[left], face, int((left + 1 - a) * 32));
        edge(p[right], fold, int((b - right) * 32));
    }
}

bool Stage::submit(Canvas& canvas) const
{
    // Match the LCD's 16-pixel damage alignment, then coalesce spans
    // vertically so tall ribbons don't cost a command per tile row.
    auto pending = _tiles;
    for (int row = 0; row < rows; ++row) {
        while (pending[row]) {
            const int first  = __builtin_ctz(pending[row]);
            const bool fixed = _lineOnly[row] & (1 << first);
            auto group       = [&](int r) { return pending[r] & (fixed ? _lineOnly[r] : ~_lineOnly[r]); };
            int end          = first + 1;
            while (end < columns && (group(row) & (1 << end))) ++end;
            const int bits = (1 << end) - (1 << first);
            int bottom     = row;
            do {
                pending[bottom++] &= ~bits;
            } while (bottom < rows && (group(bottom) & bits) == bits);
            const Point pos{int16_t(first * tileWidth), int16_t(row * tileHeight)};
            const auto src = SurfaceView::FromRgb565(_pixels.data() + pos.y * stride + pos.x, (end - first) * tileWidth,
                                                     (bottom - row) * tileHeight, stride);
            if (!canvas.BlitSurface(2000 + row * columns + first, src, pos, fixed ? _lineRevision : _revision))
                return false;
        }
    }
    return true;
}
}  // namespace tab5::magic
