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

// Radius in 1/32-pixel units. Both arc bounds and coverage use this
// table, so a strike only visits the thin stroke, without per-pixel sqrt.
constexpr int limit     = 64;
constexpr auto distance = [] {
    std::array<uint16_t, limit * limit + 1> table{};
    int r = 0;
    for (int i = 0; i <= limit * limit; ++i) {
        while ((r + 1) * (r + 1) <= i * 1024) ++r;
        table[i] = r;
    }
    return table;
}();

// Projected bars and the judgement line share the same subpixel edges.
void column(uint16_t* p, float top, int height, uint16_t fill, int opacity)
{
    const int row = int(top);
    if (top < 0 || row + height >= screen.height) return;
    const int sub = int((top - row) * 32);
    p += row * stride;
    edge(*p, fill, ((32 - sub) * opacity) >> 5);
    for (int j = 1; j < height; ++j) {
        if (opacity == 32)
            p[j * stride] = fill;
        else
            edge(p[j * stride], fill, opacity);
    }
    edge(p[height * stride], fill, (sub * opacity) >> 5);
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
    _slope            = slope;
    _lineY            = steady ? y : -1;
    _tiles            = _lineOnly;
    const auto fill   = color(0xffffff, 255);
    const int opacity = (255 - pulse / 2 + 4) / 8;
    const int h       = 3 + pulse / 48;
    const int end     = (stride + span) / 2;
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
            column(_pixels.data() + x, top, h, fill, opacity);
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
        const int fresh = bits & ~_tiles[row];
        _tiles[row] |= bits;
        _lineOnly[row] &= ~bits;
        for (int col = first; col <= last; ++col) {
            auto& used          = _used[row][col];
            const uint8_t left  = std::max(x0, col * tileWidth) / alignment;
            const uint8_t right = (std::min(x1, (col + 1) * tileWidth) + alignment - 1) / alignment;
            if (fresh & (1 << col)) {
                // The buffer starts black. On reuse only clear columns painted
                // the last time this tile was visible, even after a gap.
                if (used.right > used.left) {
                    auto p          = _pixels.data() + row * tileHeight * stride + used.left * alignment;
                    const int bytes = (used.right - used.left) * alignment * sizeof(*p);
                    for (int i = 0; i < tileHeight; ++i) std::memset(p + i * stride, 0, bytes);
                }
                used = {left, right};
            } else {
                used.left  = std::min(used.left, left);
                used.right = std::max(used.right, right);
            }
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
            column(_pixels.data() + left, top, height, fill, opacity);
        }
    }
}

void Stage::ripple(int x, float y, float radius, float progress, uint32_t rgb, bool open)
{
    if (x < 0 || x >= stride) return;
    const int center  = int(y + (x - 640) * _slope + .5f);
    const int r       = std::clamp(int(radius * 32), 0, limit * 32);
    const int half    = int(48 - 30 * progress);
    const int outer   = std::min(limit, (r + half + 47) / 32);
    const int inner   = std::max(0, (r - half - 16) / 32);
    const int opacity = int(32 * (1 - progress * progress));
    const auto fill   = color(rgb, 255);
    const int first = std::max(0, x - outer), last = std::min(stride, x + outer);
    // Open the ring along the rolling judgement line as it fades.
    const int gap   = open ? int(outer * progress * progress * 32) : 0;
    const int slope = int(_slope * 1024);
    for (int dy = 0; dy < outer; ++dy) {
        const int yy    = dy * (dy + 1);
        const int start = distance[std::max(0, inner * inner - yy)] / 32;
        const int end   = (distance[outer * outer - yy] + 31) / 32;
        for (int row : {center - dy - 1, center + dy}) {
            if (row < 0 || row >= screen.height) continue;
            const int offset = (row - center) * 32 + 16;
            if (std::abs(offset) + (std::abs(slope) * end >> 5) < gap) continue;
            cover(first, row, last, row + 1);
            auto p = _pixels.data() + row * stride;
            for (int dx = start; dx < end; ++dx) {
                const int d     = distance[std::min(limit * limit, yy + dx * (dx + 1) + 1)];
                const int alpha = std::clamp(half + 16 - std::abs(d - r), 0, 32) * opacity >> 5;
                const int roll  = (slope * (2 * dx + 1)) >> 6;
                if (x - dx > 0 && std::abs(offset + roll) >= gap) edge(p[x - dx - 1], fill, alpha);
                if (x + dx < stride && std::abs(offset - roll) >= gap) edge(p[x + dx], fill, alpha);
            }
        }
    }
}

void Stage::outline(Shape shape, int x, float y, float radius, float angle, float progress, uint32_t rgb)
{
    if (shape == Circle) {
        ripple(x, y, radius, progress, rgb, false);
        return;
    }
    const float cosine = std::cos(angle) * radius, sine = std::sin(angle) * radius;
    const float center = y + (x - 640) * _slope;
    struct Vertex {
        float x, y;
    };
    auto point = [&](float u, float v) { return Vertex{x + u * cosine - v * sine, center + u * sine + v * cosine}; };
    const auto fill   = color(rgb, 255);
    const int opacity = int(32 * (1 - progress * progress));

    // Walk the longer axis of each edge. Only blend the narrow stroke,
    // never the bounding box of a rotating shape.
    auto line = [&](Vertex a, Vertex b) {
        const bool steep = std::abs(b.y - a.y) > std::abs(b.x - a.x);
        if (steep) {
            std::swap(a.x, a.y);
            std::swap(b.x, b.y);
        }
        if (a.x > b.x) std::swap(a, b);
        const float slope = (b.y - a.y) / (b.x - a.x);
        const int half    = int((48 - 30 * progress) * std::sqrt(1 + slope * slope));
        const int end     = std::min(int(b.x + 1), steep ? int(screen.height) : stride);
        for (int i = std::max(0, int(a.x)); i < end; ++i) {
            const int mid = int(32 * (a.y + (i + .5f - a.x) * slope));
            const int lo  = std::max(0, (mid - half) / 32);
            const int hi  = std::min((mid + half + 31) / 32, steep ? stride : int(screen.height));
            if (lo >= hi) continue;
            if (steep)
                cover(lo, i, hi, i + 1);
            else
                cover(i, lo, i + 1, hi);
            for (int j = lo; j < hi; ++j) {
                const int alpha = std::min(mid + half, 32 * (j + 1)) - std::max(mid - half, 32 * j);
                edge(_pixels[steep ? i * stride + j : j * stride + i], fill, alpha * opacity >> 5);
            }
        }
    };
    if (shape == Triangle) {
        const auto a = point(0, -1), b = point(.866f, .5f), c = point(-.866f, .5f);
        line(a, b);
        line(b, c);
        line(c, a);
    } else {
        const auto a = point(-.92f, -.64f), b = point(.92f, -.64f), c = point(.92f, .64f), d = point(-.92f, .64f);
        line(a, b);
        line(b, c);
        line(c, d);
        line(d, a);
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
    float step[4]{};
    for (int i = 0, j = 3; i < 4; j = i++) {
        if (y[j] != y[i]) step[i] = (x[j] - x[i]) / (y[j] - y[i]);
    }
    constexpr uint32_t blue = 0x63d7ff;
    const auto border       = color(blue, fade);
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
            int left = stride / alignment, right = 0;
            do {
                left  = std::min<int>(left, _used[bottom][first].left);
                right = std::max<int>(right, _used[bottom][end - 1].right);
                pending[bottom++] &= ~bits;
            } while (bottom < rows && (group(bottom) & bits) == bits);
            const Point pos{int16_t(left * alignment), int16_t(row * tileHeight)};
            const auto src = SurfaceView::FromRgb565(_pixels.data() + pos.y * stride + pos.x,
                                                     (right - left) * alignment, (bottom - row) * tileHeight, stride);
            if (!canvas.BlitSurface(2000 + row * columns + first, src, pos, fixed ? _lineRevision : _revision))
                return false;
        }
    }
    return true;
}
}  // namespace tab5::magic
