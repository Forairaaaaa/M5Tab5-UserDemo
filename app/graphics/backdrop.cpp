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
constexpr float _shrink    = 0.04f;
constexpr float _max_sigma = 6.f;
constexpr int _padding     = int(4 * _max_sigma);
constexpr int _stride      = _width + 2 * _padding;

// A normalized, symmetric Gaussian in source pixels. Both passes run at 1280x720.
struct Gaussian {
    int radius;
    std::array<float, _padding + 1> weights{};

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

// Quantize only at the final RGB565 write. A stationary threshold pattern
// preserves subtle gradients without adding temporal noise or tinting flat fills.
constexpr uint8_t _threshold[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

template <int Shift, int Mask>
void channel(const uint16_t* source, float* scratch, uint16_t* frame, const Gaussian& kernel, float scale)
{
    // The two launcher assets have different paper colors at their corners.
    const float paper = (source[0] >> Shift) & Mask;
#ifdef _OPENMP
#pragma omp parallel for num_threads(8) schedule(static)
#endif
    for (int y = 0; y < _height; ++y) {
        // Extend the artwork into its own paper color. Keep the filter tails
        // outside the scaled image so there's no visible rectangular cut.
        float line[_stride + 2 * _padding];
        float* samples = line + _padding;
        std::fill_n(line, 2 * _padding, paper);
        std::fill_n(samples + _padding + _width, 2 * _padding, paper);
        auto* dst = scratch + y * _stride;
        for (int x = 0; x < _width; ++x) {
            samples[x + _padding] = (source[y * _width + x] >> Shift) & Mask;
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
            float value = paper;
            const int i = u.first + _padding;
            if (i >= 0 && i < _stride - 1) {
                const float a = line[i];
                value         = a + (line[i + 1] - a) * u.fraction + outside;
            }
            const float bias = (_threshold[y & 3][x & 3] + 0.5f) / 16;
            auto& pixel      = frame[y * _width + x];
            const auto bits  = uint16_t(int(value + bias) << Shift);
            if constexpr (Shift == 11)
                pixel = bits;
            else
                pixel |= bits;
        }
    }
}
}  // namespace

void Backdrop::compose(const uint16_t* source, float progress)
{
    const Gaussian kernel(_max_sigma * progress);
    const float scale = 1 - _shrink * progress;
    channel<11, 31>(source, _scratch.get(), _frame.get(), kernel, scale);
    channel<5, 63>(source, _scratch.get(), _frame.get(), kernel, scale);
    channel<0, 31>(source, _scratch.get(), _frame.get(), kernel, scale);
}

bool Backdrop::draw(Canvas& canvas, float progress, const Snapshot::Paint& paint)
{
    const auto* source = _home.freeze(canvas, screen, 0xffffff, paint);
    if (!source) {
        return paint(canvas, screen);
    }
    if (_step < 0) {
        _scratch.reset(new (std::nothrow) float[_stride * _height]);
        _frame.reset(new (std::nothrow) uint16_t[screen.Area()]);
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
