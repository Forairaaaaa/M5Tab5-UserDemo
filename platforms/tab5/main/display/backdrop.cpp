#include "backdrop.h"
#include "gaussian.h"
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
constexpr int _controls = 32;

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
        static_cast<uint16_t*>(heap_caps_aligned_alloc(128, screen.Area() * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
#else
    return Pixels(static_cast<uint16_t*>(std::malloc(screen.Area() * 2)));
#endif
}

using Regions = std::array<Rect, _controls>;
const auto* artwork()
{
    return static_cast<const uint16_t*>(assets::launcher_bg.data);
}

// The boot worker publishes a complete set of planes to the UI thread.
struct Artwork {
    std::array<Pixels, Gaussian::levels + 1> planes;
    Regions previous{};
    std::unique_ptr<Gaussian> blur;
    std::atomic<bool> ready{false};
    CardShadow::Rest rest;
    // The worker reads the frozen home while the UI uses its sharp plane.
    // Neither the Gaussian planes nor the baked bands are read until publication.
    std::atomic<bool> busy{false}, cancel{false};

    void stop()
    {
        cancel.store(true);
#ifdef ESP_PLATFORM
        while (busy.load()) vTaskDelay(1);
#endif
    }

    void prefetch(Backdrop::Focus focus)
    {
        stop();
        rest = {};
        if (focus.destination.Empty()) return;
        rest.focus = {focus.destination, focus.secondaryDestination, focus.radius, 1, true};
        cancel.store(false);
#ifdef ESP_PLATFORM
        busy.store(true);
        auto job = [](void* arg) {
            auto& art = *static_cast<Artwork*>(arg);
            art.rest.bake(*art.blur, art.cancel);
            art.busy.store(false);
            vTaskDelete(nullptr);
        };
        if (xTaskCreatePinnedToCore(job, "blur", 4096, this, 1, nullptr, 1) != pdPASS) busy.store(false);
#else
        rest.bake(*blur, cancel);
#endif
    }

    void prepare()
    {
        Gaussian::Planes data{};
        for (size_t i = 0; i < planes.size(); ++i) {
            planes[i] = allocate();
            if (!planes[i]) {
                planes = {};
                return;
            }
            data[i] = planes[i].get();
        }
        blur.reset(new (std::nothrow) Gaussian(data));
        if (!blur) {
            planes = {};
            return;
        }
        std::memcpy(data[0], artwork(), screen.Area() * 2);
        blur->invalidate(screen);
        for (int y = 0; y < _height; y += 16) {
            blur->refresh({0, int16_t(y), _width, 16});
#ifdef ESP_PLATFORM
            vTaskDelay(1);
#endif
        }
        CardShadow::prepare();
        ready.store(true);
    }

    bool freeze(Canvas& canvas, const Snapshot::Paint& paint, Regions& regions, uint16_t* scratch)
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
            if (cmd.id < 2 || cmd.id >= regions.size()) return false;
            regions[cmd.id] = cmd.bounds.Intersect(cmd.clip).Intersect(screen);
        }
        stop();
        auto* home = planes[0].get();
        // Borrow the output buffer until the first shadow is drawn. Compare
        // the actual pixels, including removed and overlapping controls.
        Regions touched{};
        for (size_t i = 0; i < regions.size(); ++i) {
            const auto area = touched[i] = previous[i].Union(regions[i]);
            for (int y = area.y; y < area.Bottom(); ++y) {
                const auto offset = y * _width + area.x;
                std::memcpy(scratch + offset, home + offset, area.width * 2);
            }
        }
        for (const auto& area : previous) {
            for (int y = area.y; y < area.Bottom(); ++y) {
                const auto offset = y * _width + area.x;
                std::memcpy(home + offset, artwork() + offset, area.width * 2);
            }
        }
        const auto dst = Surface::FromBytes(home, _width, _height, _width * 2, PixelFormat::kRgb565);
        SoftwareRasterizer raster;
        for (size_t i = 1; i < list.Count(); ++i) {
            const auto& cmd = list.Data()[i];
            raster.Draw(dst, {}, cmd.clip, cmd, nullptr);
        }
        raster.FinishSurface(dst);
        for (const auto& area : touched) {
            for (int y = area.y; y < area.Bottom(); ++y) {
                const auto offset = y * _width + area.x;
                if (std::memcmp(scratch + offset, home + offset, area.width * 2))
                    blur->invalidate({area.x, int16_t(y), area.width, 1});
            }
        }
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
    CardShadow shadow;
    bool prefetch  = true;
    Pixels scratch = allocate();
    float quality = 0, lastVelocity = 0;

    ~Cache()
    {
        _art.stop();
        _art.rest = {};
    }

    // Reuse the same artwork command as the live home. Only the readout
    // rectangles change command type at entry/exit, never the entire screen.
    bool drawHome(Canvas& canvas) const
    {
        if (!canvas.BlitSurface(1, assets::launcher_bg, {})) return false;
        const auto* home = _art.planes[0].get();
        for (size_t i = 2; i < regions.size(); ++i) {
            const auto r = regions[i];
            if (r.Empty()) continue;
            const auto view = SurfaceView::FromRgb565(home + r.y * _width + r.x, r.width, r.height, _width);
            if (!canvas.BlitSurface(i, view, {r.x, r.y})) return false;
        }
        return true;
    }
};

Backdrop::Backdrop()                               = default;
Backdrop::~Backdrop()                              = default;
Backdrop& Backdrop::operator=(Backdrop&&) noexcept = default;

void Backdrop::switchCard()
{
    if (_cache) {
        _cache->shadow.switchCard();
        _cache->prefetch = true;
    }
}

bool Backdrop::draw(Canvas& canvas, float depth, Focus focus, const Snapshot::Paint& paint)
{
    if (!_cache && !_home.ready() && depth < 0.002f && focus.progress < 0.002f) return paint(canvas, screen);
    if (!_home.ready() && !_cache) {
        if (_art.ready.load()) _cache.reset(new (std::nothrow) Cache);
        if (_cache && (!_cache->scratch || !_art.freeze(canvas, paint, _cache->regions, _cache->scratch.get())))
            _cache.reset();
    }
    if (!_cache) return _home.draw(canvas, 1, screen, {}, 255, 0xffffff, paint);
    if (_cache->prefetch) {
        _art.prefetch(focus);
        _cache->prefetch = false;
    }
    // Full travel is 1. Use only the shadow during the fast portion of
    // the spring, then ease the local blur back in as the card settles.
    const bool settled = focus.velocity == 0;
    float quality      = focus.closing ? 0.f : std::clamp((1.4f - std::abs(focus.velocity)) / 1.3f, 0.f, 1.f);
#ifdef ESP_PLATFORM
    if (_art.busy.load()) {
        if (quality > 0 && settled && focus.progress >= 1) {
            while (_art.busy.load()) vTaskDelay(1);
        } else {
            quality = 0;
        }
    }
#endif
    // If the worker finishes late, ramp up over several frames instead of
    // jumping from a sharp shadow directly to the widest kernel.
    if (!settled) {
        const float step = focus.velocity == _cache->lastVelocity ? 0.f : 0.375f;
        quality          = std::min(quality, _cache->quality + step);
    }
    _cache->lastVelocity = focus.velocity;
    _cache->quality      = quality;
    return _cache->drawHome(canvas) && _cache->shadow.draw(canvas, *_art.blur, _cache->scratch.get(), depth, focus,
                                                           quality, quality ? &_art.rest : nullptr);
}

}  // namespace tab5
