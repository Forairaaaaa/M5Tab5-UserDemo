#include "backdrop.h"
#include "renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <new>

namespace tab5 {

namespace {
using namespace mcui::render;
constexpr int _width = screen.width, _height = screen.height;
constexpr float _shrink = 0.04f;
// Light appearance of UIBlurEffect.Style.regular, including the source-over tint.
constexpr float _max_sigma  = 30.f;
constexpr float _saturation = 1.8f;
constexpr float _tint_white = 1.f;
constexpr float _tint_alpha = 0.30f;
constexpr int _radius       = int(4 * _max_sigma);
// Only keep the filter tails that can come into view as the artwork recedes.
constexpr int _margin = int(_width * _shrink / (2 * (1 - _shrink))) + 2;
constexpr int _stride = _width + 2 * _margin;

// A normalized, symmetric Gaussian in source pixels. Both passes run at 1280x720.
struct Gaussian {
    int radius;
    std::array<float, _radius + 1> weights{};

    explicit Gaussian(float sigma) : radius(int(std::ceil(4 * sigma)))
    {
        float sum  = 1;
        weights[0] = 1;
        for (int i = 1; i <= radius; ++i) {
            weights[i] = std::exp(-0.5f * i * i / (sigma * sigma));
            sum += 2 * weights[i];
        }
        for (auto& weight : weights) weight /= sum;
    }

    float at(int offset) const
    {
        return std::abs(offset) <= radius ? weights[std::abs(offset)] : 0;
    }
};

struct Sample {
    int first;
    float fraction;

    Sample(int index, int size, float scale)
    {
        const float center = (size - 1) * 0.5f;
        const float pos    = (index - center) / scale + center;
        first              = int(std::floor(pos));
        fraction           = pos - first;
    }
};

// Screen-space R2 dithering keeps smooth RGB565 gradients stationary.
float threshold(int x, int y)
{
    const uint32_t phase = 0xc13fa9a9u * x + 0x91e10da5u * y;
    return ((phase >> 24) + 0.5f) / 256;
}

// Saturate the blurred colors and composite the tint before quantizing.
uint16_t composite(float r, float g, float b, float progress, float bias)
{
    const float luma  = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    const float gain  = 1 + (_saturation - 1) * progress;
    const float alpha = _tint_alpha * progress;
    const auto encode = [&](float component, int maxCode) {
        const float saturated = std::clamp(luma + gain * (component - luma), 0.f, 1.f);
        return int((saturated + alpha * (_tint_white - saturated)) * maxCode + bias);
    };
    return uint16_t((encode(r, 31) << 11) | (encode(g, 63) << 5) | encode(b, 31));
}

template <int Shift, int Mask, typename Write>
void channel(const uint16_t* source, float* scratch, const Gaussian& kernel, float scale, Write write)
{
    // The two launcher assets have different paper colors at their corners.
    const float paper = (source[0] >> Shift) & Mask;
#ifdef _OPENMP
#pragma omp parallel for num_threads(8) schedule(static)
#endif
    for (int y = 0; y < _height; ++y) {
        // Extend the artwork into its own paper color. Keep the filter tails
        // outside the scaled image so there's no visible rectangular cut.
        float line[_stride + 2 * _radius];
        float* samples = line + _radius;
        std::fill_n(line, _radius + _margin, paper);
        std::fill_n(samples + _margin + _width, _radius + _margin, paper);
        auto* dst = scratch + y * _stride;
        for (int x = 0; x < _width; ++x) {
            samples[x + _margin] = (source[y * _width + x] >> Shift) & Mask;
        }
        for (int x = 0; x < _stride; ++x) {
            dst[x] = samples[x] * kernel.weights[0];
        }
        for (int i = 1; i <= kernel.radius; ++i) {
            const float w = kernel.weights[i];
            for (int x = 0; x < _stride; ++x) {
                dst[x] += (samples[x - i] + samples[x + i]) * w;
            }
        }
    }

#ifdef _OPENMP
#pragma omp parallel for num_threads(8) schedule(static)
#endif
    for (int y = 0; y < _height; ++y) {
        // Fold the vertical subpixel translation into the convolution weights.
        const Sample v(y, _height, scale);
        float line[_stride]{};
        float outside = 0;
        for (int i = -kernel.radius; i <= kernel.radius + 1; ++i) {
            const float w = kernel.at(i) * (1 - v.fraction) + kernel.at(i - 1) * v.fraction;
            int row       = v.first + i;
            if (row < 0 || row >= _height) {
                outside += paper * w;
                continue;
            }
            const auto* src = scratch + row * _stride;
            for (int x = 0; x < _stride; ++x) {
                line[x] += src[x] * w;
            }
        }
        for (int x = 0; x < _width; ++x) {
            const Sample u(x, _width, scale);
            const int i       = u.first + _margin;
            const float a     = line[i];
            const float value = a + (line[i + 1] - a) * u.fraction + outside;
            write(x, y, std::clamp(value / Mask, 0.f, 1.f));
        }
    }
}
}  // namespace

void Backdrop::compose(const uint16_t* source, float progress)
{
    const Gaussian kernel(_max_sigma * progress);
    const float scale = 1 - _shrink * progress;
    // Reuse the red plane for the finished frame once all three channels are available.
    auto* red   = _frame.get();
    auto* green = red + screen.Area();
    channel<11, 31>(source, _scratch.get(), kernel, scale,
                    [&](int x, int y, float r) { red[y * _width + x] = uint16_t(r * 65535 + 0.5f); });
    channel<5, 63>(source, _scratch.get(), kernel, scale,
                   [&](int x, int y, float g) { green[y * _width + x] = uint16_t(g * 65535 + 0.5f); });
    channel<0, 31>(source, _scratch.get(), kernel, scale, [&](int x, int y, float b) {
        const int i = y * _width + x;
        red[i]      = composite(red[i] / 65535.f, green[i] / 65535.f, b, progress, threshold(x, y));
    });
}

bool Backdrop::draw(Canvas& canvas, float progress, const Snapshot::Paint& paint)
{
    const auto* source = _home.freeze(canvas, screen, 0xffffff, paint);
    if (!source) {
        return paint(canvas, screen);
    }
    if (_step < 0) {
        _scratch.reset(new (std::nothrow) float[_stride * _height]);
        _frame.reset(new (std::nothrow) uint16_t[2 * screen.Area()]);
        if (!_scratch || !_frame) {
            _scratch.reset();
            _frame.reset();
        }
    }
    const int step = std::lround(std::clamp(progress, 0.f, 1.f) * 256);
    if (_step != step) {
        if (step && _frame) compose(source, step / 256.f);
        _step = step;
        ++_version;
    }
    const auto* pixels = step && _frame ? _frame.get() : source;
    return canvas.BlitSurface(1, SurfaceView::FromRgb565(pixels, _width, _height, _width), {}, _version);
}

}  // namespace tab5
