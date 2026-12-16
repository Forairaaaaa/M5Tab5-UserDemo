#include "entrance.h"
#include "renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <new>

namespace tab5 {

namespace {
using namespace mcui::render;
constexpr int _width = screen.width, _height = screen.height;

// Normalised edge positions and heights at 30 ms intervals. The near edge
// arrives first. The far edge keeps opening while the plane turns face on.
struct Pose {
    float left, right, nearHeight, farHeight;
};
constexpr Pose _poses[]  = {{-.17f, 0, .18f, .15f},       {-.11f, .055f, .26f, .21f},    {-.025f, .20f, .415f, .33f},
                            {.012f, .38f, .565f, .45f},   {.022f, .555f, .693f, .558f},  {.021f, .712f, .812f, .674f},
                            {.016f, .824f, .90f, .78f},   {.01f, .894f, .95f, .87f},     {.006f, .937f, .976f, .92f},
                            {.003f, .962f, .989f, .952f}, {.0015f, .979f, .995f, .972f}, {0, .989f, .998f, .985f},
                            {0, .995f, 1, .993f},         {0, .998f, 1, .997f},          {0, 1, 1, 1}};
constexpr uint32_t _land = (std::size(_poses) - 1) * 30;

inline uint16_t mix(uint32_t a, uint32_t b, uint32_t weight)
{
    // Two packed RB components and one G component, rounded to RGB565.
    const auto rb = ((a & 0xf81f) * (32 - weight) + (b & 0xf81f) * weight + 0x8010) >> 5;
    const auto g  = ((a & 0x07e0) * (32 - weight) + (b & 0x07e0) * weight + 0x0200) >> 5;
    return (rb & 0xf81f) | (g & 0x07e0);
}

// Prefilter the fine traces and small labels before shrinking the home artwork.
void downsample(const uint16_t* src, int w, int h, uint16_t* out)
{
    for (int y = 0; y < h; y += 2) {
        const auto* row = src + y * w;
        for (int x = 0; x < w; x += 2) {
            *out++ = mix(mix(row[x], row[x + 1], 16), mix(row[x + w], row[x + w + 1], 16), 16);
        }
    }
}

template <int Level>
uint16_t sample(const uint16_t* src, int u, int v)
{
    constexpr int w = _width >> Level, h = _height >> Level;
    const int x   = std::clamp((u >> Level) - 16, 0, (w - 1) * 32 - 1);
    const int y   = std::clamp((v >> (Level + 11)) - 16, 0, (h - 1) * 32 - 1);
    const auto* p = src + (y >> 5) * w + (x >> 5);
    return mix(mix(p[0], p[1], x & 31), mix(p[w], p[w + 1], x & 31), y & 31);
}

struct Projection {
    struct Column {
        int u, v, step;
        float side, top, bottom;
    };
    std::array<Column, _width> columns;
    float radius, strength;
    int mip;

    Rect setup(uint32_t ms)
    {
        const auto& a     = _poses[ms / 30];
        const auto& b     = _poses[ms / 30 + 1];
        const float t     = (ms % 30) / 30.f;
        const float left  = std::lerp(a.left, b.left, t) * _width;
        const float right = std::lerp(a.right, b.right, t) * _width;
        const float near  = std::lerp(a.nearHeight, b.nearHeight, t) * _height;
        const float far   = std::lerp(a.farHeight, b.farHeight, t) * _height;
        const float cy    = _height * .5f + (_height - near) * .04f;
        // Blend neighbouring levels so there is no resolution step as the window opens.
        mip          = std::clamp(int(32 * std::log2(.80f * _width / (right - left))), 0, 64);
        strength     = std::min(1.f, (_width - right) / 108.f);
        radius       = std::min(26.f, near * .068f) * strength;
        const int x0 = std::max(0, int(left) - 26);
        const int x1 = std::min(_width, int(right) + 27);
        const int y0 = std::max(0, int(cy - near * .5f) - 20);
        const int y1 = std::min(_height, int(cy + near * .5f) + 36);
        for (int x = x0; x < x1; ++x) {
            // Vertical sides give a single reciprocal depth and vertical step per column.
            const float s      = std::clamp((x + .5f - left) / (right - left), 0.f, 1.f);
            const float height = std::lerp(near, far, s);
            const float top    = cy - height * .5f;
            const float step   = _height * 65536.f / height;
            columns[x]         = {int(s * far / height * _width * 32 + .5f),
                                  int((.5f - top) * step),
                                  int(step + .5f),
                                  std::min(x + .5f - left, right - x - .5f),
                                  top,
                                  top + height};
        }
        return {int16_t(x0), int16_t(y0), int16_t(x1 - x0), int16_t(y1 - y0)};
    }

    float distance(float side, float vertical) const
    {
        if (side >= radius || vertical >= radius) return std::min(side, vertical);
        const float dx = radius - side, dy = radius - vertical;
        return radius - std::sqrt(dx * dx + dy * dy);
    }

    uint16_t edge(const Column& c, float y, uint16_t pixel) const
    {
        const float d = distance(c.side, std::min(y - c.top, c.bottom - y));
        if (d >= .5f) return pixel;
        // A soft shadow on white, offset below the window and fading at landing.
        static const auto shadow = [] {
            std::array<float, 41> ramp{};
            for (int i = 0; i < int(ramp.size()); ++i) ramp[i] = 56.f * std::erfc((i - 10) * .07857f);
            return ramp;
        }();
        const float shade = distance(c.side, std::min(y - 8 - c.top, c.bottom + 8 - y));
        const int tone    = 255 - int(strength * shadow[std::clamp(int(10.f - shade), 0, 40)]);
        auto bg           = uint16_t(((tone >> 3) << 11) | ((tone >> 2) << 5) | (tone >> 3));
        return d <= -.5f ? bg : mix(bg, pixel, int((d + .5f) * 32));
    }

    void paint(const uint16_t* src, const uint16_t* levels, Rect box, uint16_t* out) const
    {
        for (int y = box.y; y < box.Bottom(); ++y) {
            for (int x = box.x; x < box.Right(); ++x) {
                const auto& c  = columns[x];
                uint16_t pixel = 0xffff;
                if (c.side > -.5f && y + 1 > c.top && y < c.bottom) {
                    const int u = c.u, v = c.v + y * c.step;
                    if (mip == 0 || !levels)
                        pixel = sample<0>(src, u, v);
                    else {
                        const auto half = sample<1>(levels, u, v);
                        if (mip < 32)
                            pixel = mix(sample<0>(src, u, v), half, mip);
                        else
                            pixel = mix(half, sample<2>(levels + screen.Area() / 4, u, v), mip - 32);
                    }
                }
                if (c.side < radius + 1 || y < c.top + radius + 1 || y > c.bottom - radius - 1)
                    pixel = edge(c, y + .5f, pixel);
                *out++ = pixel;
            }
        }
    }
};
}  // namespace

bool HomeEntrance::draw(Canvas& canvas, uint32_t elapsed, const Snapshot::Paint& paint)
{
    const bool prepare = !_home.ready();
    const auto* src    = _home.freeze(canvas, screen, 0xffffff, paint);
    if (prepare && src) {
        _pixels.reset(new (std::nothrow) uint16_t[screen.Area()]);
        if (!_pixels) return true;
        _levels.reset(new (std::nothrow) uint16_t[screen.Area() / 4 + screen.Area() / 16]);
        if (_levels) {
            downsample(src, _width, _height, _levels.get());
            downsample(_levels.get(), _width / 2, _height / 2, _levels.get() + screen.Area() / 4);
        }
    }
    // On allocation failure keep the logo until the normal live handoff.
    if (!elapsed || !ready()) return true;
    if (elapsed >= _land) return canvas.BlitSurface(110, SurfaceView::FromRgb565(src, _width, _height, _width), {});
    Projection projection;
    const auto box = projection.setup(elapsed);
    projection.paint(src, _levels.get(), box, _pixels.get());
    const auto view = SurfaceView::FromRgb565(_pixels.get(), box.width, box.height, box.width);
    return canvas.BlitSurface(110, view, {box.x, box.y}, elapsed);
}

}  // namespace tab5
