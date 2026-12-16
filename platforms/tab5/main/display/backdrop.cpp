#include "backdrop.h"
#include "shadow.h"
#include <assets/images.h>
#include <graphics/backdrop.h>
#include <graphics/renderer.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <new>
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace tab5 {

namespace {
using namespace mcui::render;
constexpr int _width = screen.width, _height = screen.height;
// Six scaled levels, one home and one transient shadow leave space for four camera buffers.
constexpr int _steps = 6;

constexpr int _controls  = 32;
constexpr uint32_t _mask = 0x07e0f81f;

struct Release {
    void operator()(uint16_t* p) const
    {
        std::free(p);
    }
};
using Pixels = std::unique_ptr<uint16_t[], Release>;
Pixels allocate()
{
#ifdef ESP_PLATFORM
    return Pixels(
        static_cast<uint16_t*>(heap_caps_aligned_alloc(16, screen.Area() * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
#else
    return Pixels(static_cast<uint16_t*>(std::malloc(screen.Area() * 2)));
#endif
}

// Separate green from red/blue so all three channels can be interpolated in one multiply.
inline uint32_t spread(uint16_t p)
{
    return (p | uint32_t(p) << 16) & _mask;
}

inline uint32_t mix(uint32_t a, uint32_t b, unsigned weight)
{
    return (a + (((b - a) * weight + 0x02008010u) >> 5)) & _mask;
}

inline uint16_t pack(uint32_t p)
{
    return uint16_t(p | (p >> 16));
}

struct Axis {
    int16_t index;
    uint16_t fraction;

    static Axis map(int i, int size, float scale)
    {
        const float center = 0.5f * (size - 1);
        const int value    = std::lround(((i - center) / scale + center) * 32);
        if (value < 0 || value > (size - 1) * 32) return {-1, 0};
        const int index = std::min(value / 32, size - 2);
        return {int16_t(index), uint16_t(value - index * 32)};
    }
};

using Regions = std::array<Rect, _controls>;
const auto* artwork()
{
    return static_cast<const uint16_t*>(assets::launcher_bg.data);
}

struct Level {
    Pixels pixels;
    Regions previous{};
    std::array<Axis, _width> x;
    std::array<Axis, _height> y;
    uint16_t red[32], green[64], blue[32];
    float scale;
    uint16_t paper;

    uint16_t shade(uint16_t p) const
    {
        return red[p >> 11] | green[p >> 5 & 63] | blue[p & 31];
    }

    void resample(const uint16_t* src, Rect area)
    {
        for (int row = area.y; row < area.Bottom(); ++row) {
            auto* dst    = pixels.get() + row * _width;
            const auto v = y[row];
            if (v.index < 0) {
                std::fill_n(dst + area.x, area.width, paper);
                continue;
            }
            const auto* line = src + v.index * _width;
            for (int col = area.x; col < area.Right(); ++col) {
                const auto u = x[col];
                if (u.index < 0) {
                    dst[col] = paper;
                    continue;
                }
                const auto* p  = line + u.index;
                uint16_t color = p[0];
                if (color != p[1] || color != p[_width] || color != p[_width + 1]) {
                    const auto a = mix(spread(color), spread(p[1]), u.fraction);
                    const auto b = mix(spread(p[_width]), spread(p[_width + 1]), u.fraction);
                    color        = pack(mix(a, b, v.fraction));
                }
                dst[col] = shade(color);
            }
        }
    }

    bool prepare(int step)
    {
        pixels = allocate();
        if (!pixels) return false;
        const float t   = float(step) / _steps;
        scale           = 1.f - 0.04f * t;
        const auto base = artwork()[0];
        auto channel    = [=](int value, int background) {
            return std::lround((value + 0.10f * t * (background - value)) * (1 - 0.06f * t));
        };
        for (int i = 0; i < 32; ++i) {
            red[i]  = channel(i, base >> 11) << 11;
            blue[i] = channel(i, base & 31);
        }
        for (int i = 0; i < 64; ++i) green[i] = channel(i, (base >> 5) & 63) << 5;
        paper = shade(base);
        for (int i = 0; i < _width; ++i) x[i] = Axis::map(i, _width, scale);
        for (int i = 0; i < _height; ++i) y[i] = Axis::map(i, _height, scale);
        resample(artwork(), screen);
        return true;
    }

    void refresh(const uint16_t* source, const Regions& regions)
    {
        for (size_t i = 0; i < regions.size(); ++i) {
            const auto r = regions[i].Union(previous[i]);
            if (r.Empty()) continue;
            const int x0 = int((r.x - _width / 2) * scale + _width / 2) - 2;
            const int y0 = int((r.y - _height / 2) * scale + _height / 2) - 2;
            resample(source, screen.Intersect({int16_t(x0), int16_t(y0), int16_t(r.width + 5), int16_t(r.height + 5)}));
        }
        previous = regions;
    }
};

// The UI thread owns all published layers. The worker builds from immutable artwork only.
struct Artwork {
    Pixels home;
    Regions previous{};
    std::unique_ptr<Level[]> layers;
    std::atomic<int> ready{0};

    void prepare()
    {
        layers.reset(new (std::nothrow) Level[_steps]);
        home = allocate();
        if (!home || !layers) return;
        std::memcpy(home.get(), artwork(), screen.Area() * 2);
        // Publish the final size first, then fill intermediate sizes.
        for (int i = 0; i < _steps; ++i) {
            if (!layers[i].prepare(_steps - i)) break;
            ready.store(i + 1);
#ifdef ESP_PLATFORM
            vTaskDelay(1);
#endif
        }
    }

    bool freeze(Canvas& canvas, const Snapshot::Paint& paint, Regions& regions)
    {
        auto commands = std::unique_ptr<StaticDisplayList<_controls>>(new (std::nothrow) StaticDisplayList<_controls>);
        if (!commands) return false;
        auto& list = commands->List();
        Canvas body(list, screen, canvas.GetFrameArena());
        if (!paint(body, screen) || !list.Count() || body.TruncatedTextCount() || body.IgnoredTransformCount())
            return false;
        const auto& base = list.Data()[0];
        if (base.type != CmdType::kBlitSurface || base.payload.blit_surface.src.data != artwork()) return false;
        for (size_t i = 1; i < list.Count(); ++i) {
            const auto& cmd = list.Data()[i];
            if (cmd.id >= regions.size()) return false;
            regions[cmd.id] = cmd.bounds.Intersect(cmd.clip).Intersect(screen);
        }
        for (const auto& area : previous) {
            for (int y = area.y; y < area.Bottom(); ++y) {
                const auto offset = y * _width + area.x;
                std::memcpy(home.get() + offset, artwork() + offset, area.width * 2);
            }
        }
        const auto dst = Surface::FromBytes(home.get(), _width, _height, _width * 2, PixelFormat::kRgb565);
        SoftwareRasterizer raster;
        for (size_t i = 1; i < list.Count(); ++i) {
            const auto& cmd = list.Data()[i];
            raster.Draw(dst, {}, cmd.clip, cmd, nullptr);
        }
        raster.FinishSurface(dst);
        previous = regions;
        return true;
    }
};
Artwork _art;

}  // namespace

void prepare_backdrop()
{
#ifdef ESP_PLATFORM
    xTaskCreatePinnedToCore(
        [](void*) {
            _art.prepare();
            vTaskDelete(nullptr);
        },
        "backdrop", 4096, nullptr, 1, nullptr, 1);
#else
    _art.prepare();
#endif
}

struct Backdrop::Cache {
    Regions regions{};
    std::array<bool, _steps> refreshed{};
    int count = 0;
    int last  = -1;
    CardShadow shadow;
    Pixels scratch;

    const uint16_t* select(int level)
    {
        if (!level || !count) return _art.home.get();
        const int index = _steps - level;
        auto& layer     = _art.layers[index];
        if (!refreshed[index]) {
            layer.refresh(_art.home.get(), regions);
            refreshed[index] = true;
        }
        return layer.pixels.get();
    }
};

Backdrop::Backdrop()                               = default;
Backdrop::~Backdrop()                              = default;
Backdrop& Backdrop::operator=(Backdrop&&) noexcept = default;

void Backdrop::switchCard()
{
    if (_cache) _cache->shadow.switchCard();
}

bool Backdrop::draw(Canvas& canvas, float depth, Focus focus, const Snapshot::Paint& paint)
{
    // Keep the current home commands on the first tap. Switching to a full
    // bitmap before the first visible scale step invalidates the entire screen.
    if (!_cache && !_home.ready() && depth < 0.002f && focus.progress < 0.002f) return paint(canvas, screen);
    if (!_home.ready() && !_cache) {
        _cache.reset(new (std::nothrow) Cache);
        if (_cache) {
            _cache->count = _art.ready.load();
            if (!_cache->count || !_art.freeze(canvas, paint, _cache->regions))
                _cache.reset();
            else
                _cache->scratch = allocate();
        }
    }
    if (!_cache) return _home.draw(canvas, 1, screen, {}, 255, 0xffffff, paint);
    auto& c   = *_cache;
    int level = std::lround(std::clamp(depth, 0.f, 1.f) * _steps);
    if (level && level <= _steps - c.count) level = level * 2 > _steps - c.count ? _steps - c.count + 1 : 0;
    if (level != c.last) {
        ++_version;
        c.last = level;
    }
    const auto* pixels = c.select(level);
    return canvas.BlitSurface(1, SurfaceView::FromRgb565(pixels, _width, _height, _width), {}, _version) &&
           (!c.scratch || c.shadow.draw(canvas, pixels, c.scratch.get(), depth, focus));
}

}  // namespace tab5
