#include "backdrop.h"
#include "renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <new>

namespace tab5 {

namespace {
using namespace mcui::render;
using Focus          = Backdrop::Focus;
constexpr int _width = screen.width, _height = screen.height;
constexpr float _shrink      = 0.04f;
constexpr float _dim_alpha   = 0.06f;
constexpr float _paper_alpha = 0.20f;
// A soft black shadow and a much smaller amount of defocus in its footprint.
constexpr int _offset         = _height / 80;
constexpr int _shadow_sigma   = 2 * _offset;
constexpr float _shadow_alpha = 0.5f;
constexpr float _blur_sigma   = 0.2f * _offset;
constexpr int _radius         = int(4 * _blur_sigma) + 1;
constexpr int _padding        = int(_width * _shrink / (2 * (1 - _shrink))) + _radius + 2;
constexpr int _stride         = _width + 2 * _padding;
constexpr int _rows           = _height + 2 * _padding;

// A rounded rectangle is a box minus four corner cutouts. Cache the Gaussian
// integral of one cutout so the moving card can reuse it at any size.
class Shadow {
public:
    bool prepare(int radius)
    {
        if (radius == _radius && _corner) return true;
        _radius = radius;
        _side   = 2 * _extent + radius;
        _corner.reset(new (std::nothrow) float[_side * _side]{});
        if (!_corner) return false;
        auto cdf = [](float x) { return 0.5f * std::erfc(-x / (_shadow_sigma * std::sqrt(2.f))); };
        for (int x = -_extent; x < _extent; ++x) _edge[x + _extent] = cdf(x + 0.5f);
        for (int row = 0; row < radius; ++row) {
            const float dy    = radius - row - 0.5f;
            const float inset = radius - std::sqrt(radius * radius - dy * dy);
            for (int x = 0; x < _side; ++x) {
                const float left  = x - _extent + 0.5f;
                const float strip = cdf(left) - cdf(left - inset);
                for (int y = 0; y < _side; ++y) {
                    const int top = y - _extent - row;
                    _corner[y * _side + x] += strip * (edge(top) - edge(top - 1));
                }
            }
        }
        return true;
    }

    float coverage(const Focus& focus, int x, int y) const
    {
        const auto first = coverage(focus.primary, x, y - _offset);
        if (focus.secondary.Empty()) return first;
        return std::max(first, coverage(focus.secondary, x, y - _offset));
    }

private:
    static constexpr int _extent = 4 * _shadow_sigma;
    int _radius = 0, _side = 0;
    std::array<float, 2 * _extent> _edge{};
    std::unique_ptr<float[]> _corner;

    float edge(int d) const
    {
        if (d < -_extent) return 0;
        if (d >= _extent) return 1;
        return _edge[d + _extent];
    }

    float cutout(int x, int y) const
    {
        if (x >= _extent + _radius || y >= _extent + _radius) return 0;
        return _corner[(y + _extent) * _side + x + _extent];
    }

    float coverage(Rect box, int x, int y) const
    {
        const int left = x - box.x, right = box.width - 1 - left;
        const int top = y - box.y, bottom = box.height - 1 - top;
        if (std::min({left, right, top, bottom}) < -_extent) return 0;
        const float area = (edge(left) + edge(right) - 1) * (edge(top) + edge(bottom) - 1);
        return std::max(0.f,
                        area - cutout(left, top) - cutout(right, top) - cutout(left, bottom) - cutout(right, bottom));
    }
};

// Small, normalized Gaussian kernels for the backdrop itself, in source pixels.
struct Kernel {
    int radius = 0;
    std::array<float, 2 * _radius + 3> weights{};

    void init(float sigma)
    {
        radius    = int(std::ceil(4 * sigma));
        float sum = 0;
        for (int i = -radius; i <= radius; ++i) {
            const float w            = i == 0 ? 1.f : std::exp(-0.5f * i * i / (sigma * sigma));
            weights[_radius + 1 + i] = w;
            sum += w;
        }
        for (auto& w : weights) w /= sum;
    }

    float weight(int i, float fraction) const
    {
        const auto* center = weights.data() + _radius + 1;
        return center[i] + fraction * (center[i - 1] - center[i]);
    }
};

struct Sample {
    int index;
    float fraction;
    Sample(int pos, int length, float scale)
    {
        const float center = (length - 1) * 0.5f;
        const float value  = (pos - center) / scale + center + _padding;
        index              = int(value);
        fraction           = value - index;
    }
};

struct Rgb {
    float r, g, b;

    void add(uint16_t p, float weight)
    {
        r += (p >> 11) * weight;
        g += ((p >> 5) & 63) * weight;
        b += (p & 31) * weight;
    }

    Rgb mix(Rgb other, float amount) const
    {
        return {r + (other.r - r) * amount, g + (other.g - g) * amount, b + (other.b - b) * amount};
    }
};

// Fold bilinear sampling into both axes of the local Gaussian.
Rgb sample(const uint16_t* source, Sample u, Sample v, const Kernel& kernel)
{
    const auto* center = source + v.index * _stride + u.index;
    Rgb color{};
    if (!kernel.radius) {
        color.add(center[0], (1 - u.fraction) * (1 - v.fraction));
        color.add(center[1], u.fraction * (1 - v.fraction));
        color.add(center[_stride], (1 - u.fraction) * v.fraction);
        color.add(center[_stride + 1], u.fraction * v.fraction);
        return color;
    }
    for (int y = -kernel.radius; y <= kernel.radius + 1; ++y) {
        const auto* line = center + y * _stride;
        const float wy   = kernel.weight(y, v.fraction);
        for (int x = -kernel.radius; x <= kernel.radius + 1; ++x) {
            color.add(line[x], wy * kernel.weight(x, u.fraction));
        }
    }
    return color;
}

uint16_t composite(Rgb rgb, float transmission, int x, int y)
{
    // Stationary R2 dithering keeps the dark tail smooth on RGB565.
    const uint32_t phase = 0xc13fa9a9u * x + 0x91e10da5u * y;
    const float bias     = ((phase >> 24) + 0.5f) / 256;
    auto encode          = [&](float channel) { return int(channel * transmission + bias); };
    return uint16_t((encode(rgb.r) << 11) | (encode(rgb.g) << 5) | encode(rgb.b));
}

bool same(Rect a, Rect b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

// Skip only the solid interior, leaving the border and antialiased corners intact.
bool covered(Rect box, int radius, int x, int y)
{
    const int dx = std::min(x - box.x, box.x + box.width - 1 - x);
    const int dy = std::min(y - box.y, box.y + box.height - 1 - y);
    return dx >= 1 && dy >= 1 && (dx >= radius || dy >= radius);
}
}  // namespace

struct Backdrop::Cache {
    Shadow shadow;
    std::array<Kernel, 129> kernels;
    std::unique_ptr<uint16_t[]> source, frame;
    std::unique_ptr<uint8_t[]> flat;
    Focus current{}, outgoing{};
    float depth = -1;

    // Largest uniform square starting at each pixel, capped at the widest filter footprint.
    void indexUniformAreas()
    {
        flat.reset(new (std::nothrow) uint8_t[_stride * _rows]);
        if (!flat) return;
        std::fill_n(flat.get(), _stride * _rows, 1);
        for (int y = _rows - 2; y >= 0; --y) {
            for (int x = _stride - 2; x >= 0; --x) {
                const int i = y * _stride + x;
                if (source[i] != source[i + 1] || source[i] != source[i + _stride] ||
                    source[i] != source[i + _stride + 1])
                    continue;
                flat[i] =
                    1 + std::min({flat[i + 1], flat[i + _stride], flat[i + _stride + 1], uint8_t(2 * _radius + 1)});
            }
        }
    }

    Rgb filtered(Sample u, Sample v, const Kernel& kernel) const
    {
        // Bilinear interpolation samples one extra row and column beyond the Gaussian.
        const int r     = kernel.radius;
        const int first = (v.index - r) * _stride + u.index - r;
        if (flat && flat[first] >= 2 * r + 2) {
            Rgb color{};
            color.add(source[first], 1.f);
            return color;
        }
        return sample(source.get(), u, v, kernel);
    }

    bool build(const uint16_t* pixels)
    {
        source.reset(new (std::nothrow) uint16_t[_stride * _rows]);
        frame.reset(new (std::nothrow) uint16_t[screen.Area()]);
        if (!source || !frame) return false;
        // Extend into the artwork's own paper color through the scale transform.
        std::fill_n(source.get(), _stride * _rows, pixels[0]);
        for (int y = 0; y < _height; ++y) {
            std::copy_n(pixels + y * _width, _width, source.get() + (y + _padding) * _stride + _padding);
        }
        indexUniformAreas();
        for (size_t i = 0; i < kernels.size(); ++i) kernels[i].init(_blur_sigma * i / (kernels.size() - 1));
        return true;
    }

    bool compose(float progress, Focus focus)
    {
        if (progress == depth && focus.progress == current.progress && same(focus.primary, current.primary) &&
            same(focus.secondary, current.secondary) && focus.radius == current.radius &&
            focus.opaque == current.opaque)
            return false;
        current                = focus;
        depth                  = progress;
        const float scale      = 1 - _shrink * depth;
        const float brightness = 1 - _dim_alpha * depth;
        const float fade       = _paper_alpha * depth;
        Rgb paper{};
        paper.add(source[0], 1.f);
        // The new spring starts at zero while the background keeps its depth.
        const float now      = std::min(depth, focus.progress);
        const float previous = outgoing.primary.Empty() ? 0.f : depth - now;
#ifdef _OPENMP
#pragma omp parallel for num_threads(8) schedule(static)
#endif
        for (int y = 0; y < _height; ++y) {
            const Sample v(y, _height, scale);
            for (int x = 0; x < _width; ++x) {
                if (focus.opaque &&
                    (covered(focus.primary, focus.radius, x, y) || covered(focus.secondary, focus.radius, x, y))) {
                    frame[y * _width + x] = 0;
                    continue;
                }
                float amount = now * shadow.coverage(focus, x, y);
                if (previous > 0) amount += previous * shadow.coverage(outgoing, x, y);
                const auto index = int(std::min(1.f, 2 * amount) * (kernels.size() - 1) + 0.5f);
                const auto color = filtered(Sample(x, _width, scale), v, kernels[index]);
                frame[y * _width + x] =
                    composite(color.mix(paper, fade), brightness * (1 - _shadow_alpha * amount), x, y);
            }
        }
        return true;
    }
};

Backdrop::Backdrop()                               = default;
Backdrop::~Backdrop()                              = default;
Backdrop& Backdrop::operator=(Backdrop&&) noexcept = default;

void Backdrop::switchCard()
{
    if (_cache) _cache->outgoing = _cache->current;
}

bool Backdrop::draw(Canvas& canvas, float depth, Focus focus, const Snapshot::Paint& paint)
{
    const bool first   = !_home.ready();
    const auto* source = _home.freeze(canvas, screen, 0xffffff, paint);
    if (!source) return paint(canvas, screen);
    if (first) {
        _cache.reset(new (std::nothrow) Cache);
        if (_cache && !_cache->build(source)) _cache.reset();
    }
    if (_cache && !_cache->shadow.prepare(focus.radius)) _cache.reset();
    auto quantize  = [](float p) { return std::round(std::clamp(p, 0.f, 1.f) * 256) / 256; };
    focus.progress = quantize(focus.progress);
    depth          = quantize(depth);
    if (_cache && _cache->compose(depth, focus)) ++_version;
    const auto* pixels = _cache && depth > 0 ? _cache->frame.get() : source;
    return canvas.BlitSurface(1, SurfaceView::FromRgb565(pixels, _width, _height, _width), {}, _version);
}

}  // namespace tab5
