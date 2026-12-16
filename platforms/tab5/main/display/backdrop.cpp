#include "backdrop.h"
#include "gaussian.h"
#include "shadow.h"
#include <assets/images.h>
#include <graphics/backdrop.h>
#include <graphics/renderer.h>
#include <atomic>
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
        static_cast<uint16_t*>(heap_caps_aligned_alloc(16, screen.Area() * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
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
        ready.store(true);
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
            if (cmd.id < 2 || cmd.id >= regions.size()) return false;
            regions[cmd.id] = cmd.bounds.Intersect(cmd.clip).Intersect(screen);
        }
        auto* home = planes[0].get();
        for (const auto& area : previous) {
            blur->invalidate(area);
            for (int y = area.y; y < area.Bottom(); ++y) {
                const auto offset = y * _width + area.x;
                std::memcpy(home + offset, artwork() + offset, area.width * 2);
            }
        }
        const auto dst = Surface::FromBytes(home, _width, _height, _width * 2, PixelFormat::kRgb565);
        SoftwareRasterizer raster;
        for (size_t i = 1; i < list.Count(); ++i) {
            const auto& cmd = list.Data()[i];
            blur->invalidate(regions[cmd.id]);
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
    CardShadow shadow;
    Pixels scratch;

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
    if (_cache) _cache->shadow.switchCard();
}

bool Backdrop::draw(Canvas& canvas, float depth, Focus focus, const Snapshot::Paint& paint)
{
    if (!_cache && !_home.ready() && depth <= 0 && focus.progress <= 0) return paint(canvas, screen);
    if (!_home.ready() && !_cache) {
        if (_art.ready.load()) _cache.reset(new (std::nothrow) Cache);
        if (_cache) {
            if (!_art.freeze(canvas, paint, _cache->regions))
                _cache.reset();
            else
                _cache->scratch = allocate();
        }
    }
    if (!_cache) return _home.draw(canvas, 1, screen, {}, 255, 0xffffff, paint);
    return _cache->drawHome(canvas) &&
           (!_cache->scratch || _cache->shadow.draw(canvas, *_art.blur, _cache->scratch.get(), depth, focus));
}

}  // namespace tab5
