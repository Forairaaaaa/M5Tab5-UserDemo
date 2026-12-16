#include "shadow.h"
#include <algorithm>
#include <cmath>

namespace tab5 {
namespace {
using namespace mcui::render;
#include "shadow_table.inc"

constexpr int _shift      = 9;
constexpr int _stride     = screen.width;
constexpr uint32_t _mask  = 0x07e0f81f;
constexpr uint32_t _round = 0x02008010;

inline uint32_t spread(uint16_t p)
{
    return (p | uint32_t(p) << 16) & _mask;
}

inline unsigned mask(Rect box, int x, int y)
{
    const int u       = std::min(x - box.x, box.Right() - 1 - x) + reach;
    const int v       = std::min(y - box.y, box.Bottom() - 1 - y) + reach;
    constexpr int end = 2 * reach + radius;
    return u < 0 || v < 0 ? 0 : coverage[std::min(v, end)][std::min(u, end)];
}

inline unsigned mask(const Backdrop::Focus& focus, int x, int y)
{
    const auto a = mask(focus.primary, x, y);
    return focus.secondary.Empty() ? a : std::max(a, mask(focus.secondary, x, y));
}

inline uint16_t filter(const uint16_t* p, unsigned amount, int x, int y)
{
    // Quantize the continuous falloff with a fixed dither phase. Never read past an edge.
    const unsigned bias = (0xc13fa9a9u * x + 0x91e10da5u * y) >> 24;
    const unsigned dark = (amount + bias * 16) >> 12;
    if (!dark) return *p;
    uint32_t c = spread(*p);
    if (amount >= 4096 && x >= 2 && y >= 2 && x < screen.width - 2 && y < screen.height - 2) {
        // A separable 1:2:1 Gaussian approximation. Increase the sample spacing close to the card.
        const int d        = amount >= 17000 ? 2 : 1;
        auto row           = [d](const uint16_t* q) { return spread(q[-d]) + 2 * spread(q[0]) + spread(q[d]); };
        const auto blurred = ((row(p - d * _stride) + 2 * row(p) + row(p + d * _stride) + (_round >> 1)) >> 4) & _mask;
        const unsigned weight = std::min(32u, amount >> 10);
        c                     = (c + (((blurred - c) * weight + _round) >> 5)) & _mask;
    }
    c = ((c * (32 - dark) + _round) >> 5) & _mask;
    return uint16_t(c | c >> 16);
}

bool same(Rect a, Rect b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
}  // namespace

void CardShadow::switchCard()
{
    _outgoing = _last;
    _strength = -1;
}

void CardShadow::add(Rect box)
{
    if (box.Empty()) return;
    auto band = [&](int x, int y, int w, int h) {
        Rect r = screen.Intersect({int16_t(x), int16_t(y), int16_t(w), int16_t(h)});
        if (!r.Empty()) _bands[_count++] = r;
    };
    const int left = box.x - reach;
    const int top  = box.y - reach + _shift;
    band(left, top, box.width + 2 * reach, reach + radius - _shift);
    band(left, box.Bottom() - radius, box.width + 2 * reach, reach + radius + _shift);
    band(left, box.y + radius, reach + 1, box.height - 2 * radius);
    band(box.Right() - 1, box.y + radius, reach + 1, box.height - 2 * radius);
}

bool CardShadow::draw(Canvas& canvas, const uint16_t* source, uint16_t* pixels, float depth, Focus focus)
{
    const int strength = std::lround(std::clamp(depth, 0.f, 1.f) * 255);
    const int current  = std::clamp(int(std::lround(focus.progress * 255)), 0, strength);
    const int prior    = _outgoing.primary.Empty() ? 0 : strength - current;
    focus.progress     = current;
    if (_source != source || _strength != strength || current != _last.progress ||
        !same(_last.primary, focus.primary) || !same(_last.secondary, focus.secondary)) {
        _source   = source;
        _strength = strength;
        _last     = focus;
        _count    = 0;
        ++_version;
        if (current) {
            add(focus.primary);
            add(focus.secondary);
        }
        if (prior) {
            add(_outgoing.primary);
            add(_outgoing.secondary);
        }
        for (size_t i = 0; i < _count; ++i) {
            const Rect r = _bands[i];
            for (int y = r.y; y < r.Bottom(); ++y) {
                for (int x = r.x; x < r.Right(); ++x) {
                    unsigned amount = current * mask(focus, x, y - _shift);
                    if (prior) amount += prior * mask(_outgoing, x, y - _shift);
                    const int index = y * _stride + x;
                    pixels[index]   = filter(source + index, amount, x, y);
                }
            }
        }
    }
    for (size_t i = 0; i < _count; ++i) {
        const auto r    = _bands[i];
        const auto view = SurfaceView::FromRgb565(pixels + r.y * _stride + r.x, r.width, r.height, _stride);
        if (!canvas.BlitSurface(2 + i, view, {r.x, r.y}, _version)) return false;
    }
    return true;
}
}  // namespace tab5
