#include "shadow.h"
#include <algorithm>
#include <cmath>

namespace tab5 {
namespace {
using namespace mcui::render;

constexpr int _shift  = 9;
constexpr int _stride = screen.width;
// Fold the dark shadow into both interpolation weights. At small sigmas
// the sampled Gaussian is almost a delta, so interpolate by center weight.
struct Blend {
    uint16_t plane, a, b;
};

#include "shadow_table.inc"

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

// During rapid travel share only the shadow strength across four pixels.
// The RGB565 colors still come from four separate frozen home pixels.
void shade(const uint16_t* source, uint16_t* target, Rect band, const Backdrop::Focus& focus, int current,
           const Backdrop::Focus& outgoing, int prior)
{
    for (int y = band.y; y < band.Bottom(); y += 2) {
        for (int x = band.x; x < band.Right(); x += 2) {
            unsigned amount = current * mask(focus, x, y - _shift);
            if (prior) amount += prior * mask(outgoing, x, y - _shift);
            const unsigned bias = (0xc13fa9a9u * x + 0x91e10da5u * y) >> 24;
            const unsigned gain = 32 - ((amount + bias * 16) >> 12);
            auto darken         = [gain](uint32_t p) {
                constexpr uint32_t channels = 0x07e0f81fu;
                const auto color            = ((((p | (p << 16)) & channels) * gain + 0x02008010u) >> 5) & channels;
                return uint16_t(color | (color >> 16));
            };
            const int i             = y * _stride + x;
            target[i]               = darken(source[i]);
            target[i + 1]           = darken(source[i + 1]);
            target[i + _stride]     = darken(source[i + _stride]);
            target[i + _stride + 1] = darken(source[i + _stride + 1]);
        }
    }
}

inline uint16_t filter(const Blend* table, const Gaussian::Planes& planes, int index, unsigned amount, int x, int y)
{
    if (!amount) return planes[0][index];
    const auto mix   = table[amount];
    const unsigned a = planes[mix.plane][index], b = planes[mix.plane + 1][index];
    // Match the reference's stationary R2 dither, including on flat paper.
    const unsigned bias = (0xc13fa9a9u * x + 0x91e10da5u * y) >> 24;
    auto channel        = [&](unsigned left, unsigned right) { return (left * mix.a + right * mix.b + bias) >> 8; };
    return uint16_t(channel(a >> 11, b >> 11) << 11 | channel(a >> 5 & 63, b >> 5 & 63) << 5 | channel(a & 31, b & 31));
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

void CardShadow::add(Rect box, bool opaque)
{
    if (box.Empty()) return;
    auto band = [&](int x, int y, int w, int h) {
        Rect r = screen.Intersect({int16_t(x), int16_t(y), int16_t(w), int16_t(h)});
        if (!r.Empty()) _bands[_count++] = r;
    };
    const int left = box.x - reach;
    const int top  = box.y - reach + _shift;
    // The outgoing card no longer covers its shadow after a switch.
    if (!opaque) {
        band(left, top, box.width + 2 * reach, box.height + 2 * reach);
        return;
    }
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

bool CardShadow::draw(Canvas& canvas, Gaussian& blur, uint16_t* pixels, float depth, Focus focus, float quality)
{
    const int strength = std::lround(std::clamp(depth, 0.f, 1.f) * 255);
    const int current  = std::clamp(int(std::lround(focus.progress * 255)), 0, strength);
    const int prior    = _outgoing.primary.Empty() ? 0 : strength - current;
    const int detail   = std::lround(quality * std::size(blends));
    focus.progress     = current;
    if (_quality != detail || _strength != strength || current != _last.progress || _last.opaque != focus.opaque ||
        !same(_last.primary, focus.primary) || !same(_last.secondary, focus.secondary)) {
        _quality  = detail;
        _strength = strength;
        _last     = focus;
        _count    = 0;
        ++_version;
        if (current) {
            add(focus.primary, focus.opaque);
            add(focus.secondary, focus.opaque);
        }
        if (prior) {
            add(_outgoing.primary, false);
            add(_outgoing.secondary, false);
        }
        for (size_t i = 0; i < _count; ++i) {
            auto& r = _bands[i];
            if (!detail) {
                r = r.AlignTo(2, 2, screen);
                shade(blur.planes()[0], pixels, r, focus, current, _outgoing, prior);
                continue;
            }
            blur.refresh(r);
            for (int y = r.y; y < r.Bottom(); ++y) {
                for (int x = r.x; x < r.Right(); ++x) {
                    unsigned amount = current * mask(focus, x, y - _shift);
                    if (prior) amount += prior * mask(_outgoing, x, y - _shift);
                    const int index = y * _stride + x;
                    pixels[index]   = filter(blends[detail - 1], blur.planes(), index, (amount + 127) / 255, x, y);
                }
            }
        }
    }
    for (size_t i = 0; i < _count; ++i) {
        const auto r    = _bands[i];
        const auto view = SurfaceView::FromRgb565(pixels + r.y * _stride + r.x, r.width, r.height, _stride);
        if (!canvas.BlitSurface(32 + i, view, {r.x, r.y}, _version)) return false;
    }
    return true;
}
}  // namespace tab5
