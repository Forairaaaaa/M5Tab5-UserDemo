#include "shadow.h"
#include <algorithm>
#include <cmath>
#include <cstring>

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

// One Gaussian sample and one weight per 2x2 cell. Keep the original four
// pixels for weak shadows, mixing in the coarse blur only near the card.
inline void filter(const uint16_t* p, uint16_t* out, unsigned amount, int x, int y)
{
    const unsigned bias = (0xc13fa9a9u * x + 0x91e10da5u * y) >> 24;
    const unsigned dark = (amount + bias * 16) >> 12;
    if (!dark) {
        std::memcpy(out, p, 4);
        std::memcpy(out + _stride, p + _stride, 4);
        return;
    }
    const uint32_t a = spread(p[0]), b = spread(p[1]), c = spread(p[_stride]), d = spread(p[_stride + 1]);
    const unsigned weight = std::min(32u, amount >> 10);
    uint32_t blur         = 0;
    if (weight >= 3) {
        uint32_t sum = a + b + c + d;
        if (amount > 12000 && x > 1 && y > 1 && x < _stride - 2 && y < screen.height - 2) {
            // Sample at +/-1.5 px with one third the inner cell's weight per tap.
            sum = 3 * sum + spread(p[-_stride - 1]) + spread(p[2 - _stride]) + spread(p[2 * _stride - 1]) +
                  spread(p[2 * _stride + 2]);
            blur = ((sum + (_round >> 1)) >> 4) & _mask;
        } else {
            blur = ((sum + (_round >> 3)) >> 2) & _mask;
        }
    }
    const unsigned gain     = 32 - dark;
    const unsigned diffuse  = weight >= 3 ? (weight * gain + 16) >> 5 : 0;
    const uint32_t lighting = blur * diffuse + _round;
    auto shade              = [=](uint32_t v) {
        uint32_t color = ((v * (gain - diffuse) + lighting) >> 5) & _mask;
        return uint16_t(color | (color >> 16));
    };
    out[0]           = shade(a);
    out[1]           = shade(b);
    out[_stride]     = shade(c);
    out[_stride + 1] = shade(d);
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
        if (!r.Empty()) _bands[_count++] = r.AlignTo(2, 2, screen);
    };
    const int left = box.x - reach;
    const int top  = box.y - reach + _shift;
    // Omit the solid interior and retain the four small rounded corners.
    band(left, top, box.width + 2 * reach, reach + 1 - _shift);
    band(left, box.Bottom() - 1, box.width + 2 * reach, reach + 1 + _shift);
    band(left, box.y, reach + 1, box.height);
    band(box.Right() - 1, box.y, reach + 1, box.height);
    for (int x : {int(box.x), box.Right() - radius}) {
        band(x, box.y, radius, radius);
        band(x, box.Bottom() - radius, radius, radius);
    }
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
            for (int y = r.y; y < r.Bottom(); y += 2) {
                for (int x = r.x; x < r.Right(); x += 2) {
                    unsigned amount = current * mask(focus, x, y - _shift);
                    if (prior) amount += prior * mask(_outgoing, x, y - _shift);
                    const int index = y * _stride + x;
                    filter(source + index, pixels + index, amount, x, y);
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
