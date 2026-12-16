#include <display/scanout.h>
#include "panel/main/pattern.h"
#include <algorithm>
#include <memory>
#include <vector>

using namespace mcui::render;
using Pixels = std::vector<uint16_t>;

// Keep each source live until the fake completion, just as a DMA reader would.
class Panel final : public tab5::Scanout {
public:
    explicit Panel(bool usePpa = true)
    {
        if (usePpa)
            configure(frame.data(), staging[0].data(), staging[1].data());
        else
            configure(frame.data());
    }

    Pixels frame = Pixels(tab5::framePixels);
    Pixels staging[2]{Pixels(tab5::stripPixels), Pixels(tab5::stripPixels)};
    int submissions = 0, waits = 0, synced = 0, reject = -1, stalled = -1;
    bool bad = false, failSync = false;

private:
    struct Transfer {
        const uint16_t* data = nullptr;
        Rect target{};
        Pixels snapshot;
    } active[2];

    bool start(int slot, const uint16_t* data, Rect target) override
    {
        if (active[slot].data || data != staging[slot].data()) bad = true;
        if (++submissions == reject) return false;
        active[slot] = {data, target, Pixels(data, data + target.Area())};
        return true;
    }

    bool wait(int slot) override
    {
        ++waits;
        auto& op = active[slot];
        if (!op.data || !std::equal(op.snapshot.begin(), op.snapshot.end(), op.data)) bad = true;
        if (stalled == slot) return false;
        const auto r = op.target;
        for (int y = 0; y < r.width; ++y) {
            for (int x = 0; x < r.height; ++x) {
                frame[(r.Bottom() - 1 - x) * 720 + r.x + y] = op.snapshot[y * r.height + x];
            }
        }
        op = {};
        return true;
    }

    bool sync(int first, int rows) override
    {
        ++synced;
        if (first < 0 || rows <= 0 || first + rows > 1280 || active[0].data || active[1].data) bad = true;
        return !failSync;
    }
};

static bool matches(const Panel& panel, const Pixels& image)
{
    if (panel.bad || !panel.presented()) return false;
    for (int y = 0; y < 720; ++y) {
        for (int x = 0; x < 1280; ++x) {
            if (panel.frame[(1279 - x) * 720 + y] != image[y * 1280 + x]) return false;
        }
    }
    return true;
}

int main()
{
    Pixels image(tab5::framePixels);
    for (int y = 0; y < 720; ++y) {
        for (int x = 0; x < 1280; ++x) image[y * 1280 + x] = (y << 6) | (x & 63);
    }
    image.front()     = 0xf800;
    image[1279]       = 0x07e0;
    image[719 * 1280] = 0x001f;
    image.back()      = 0xffff;
    Pixels raster(tab5::stripPixels);
    const auto surface = Surface::FromBytes(raster.data(), 1280, tab5::stripRows, 2560, PixelFormat::kRgb565);
    auto draw          = [&](Canvas& canvas) {
        return canvas.BlitSurface(1, SurfaceView::FromRgb565(image.data(), 1280, 720, 1280), {});
    };

    Panel ppa;
    auto renderer = std::make_unique<tab5::Renderer>(ppa, surface);
    ppa.stalled   = 0;
    if (renderer->frame(draw) || ppa.submissions != 2 || ppa.presented()) return 1;
    const auto held = ppa.staging[0];
    if (renderer->frame(draw) || ppa.submissions != 2 || ppa.staging[0] != held || ppa.bad) return 2;
    ppa.stalled = -1;
    if (!renderer->frame(draw) || !renderer->stats().full_frame || !matches(ppa, image)) return 3;
    if (ppa.submissions != 25 || ppa.synced || ppa.waits <= ppa.submissions) return 4;

    Panel fallback;
    fallback.reject = 2;
    renderer        = std::make_unique<tab5::Renderer>(fallback, surface);
    if (!renderer->frame(draw) || !matches(fallback, image)) return 5;
    if (fallback.waits != 1 || fallback.synced != 22) return 6;

    Panel blocked;
    blocked.reject  = 2;
    blocked.stalled = 0;
    renderer        = std::make_unique<tab5::Renderer>(blocked, surface);
    if (renderer->frame(draw) || blocked.synced || blocked.presented()) return 11;
    blocked.stalled = -1;
    if (!renderer->frame(draw) || !matches(blocked, image) || blocked.submissions != 2) return 12;

    Panel cpu(false);
    renderer     = std::make_unique<tab5::Renderer>(cpu, surface);
    cpu.failSync = true;
    if (renderer->frame(draw) || cpu.synced != 1 || cpu.presented()) return 7;
    cpu.failSync = false;
    if (!renderer->frame(draw) || !matches(cpu, image) || !renderer->stats().full_frame) return 8;

    // A narrow update with row padding must leave the neighbouring pixels unchanged.
    for (auto* panel : {&cpu, &ppa}) {
        const auto before = panel->frame;
        uint16_t data[]{1, 2, 77, 3, 4, 77, 5, 6, 77};
        auto patch = Surface::FromBytes(data, 2, 3, 6, PixelFormat::kRgb565);
        panel->BeginFrame(tab5::screen);
        panel->Present({1278, 717, 2, 3}, patch);
        panel->EndFrame();
        auto expected = before;
        for (int i = 0; i < 3; ++i) {
            expected[720 + 717 + i] = data[i * 3];
            expected[717 + i]       = data[i * 3 + 1];
        }
        if (!panel->presented() || panel->bad || panel->frame != expected) return 9;
        panel->BeginFrame(tab5::screen);
        panel->Present({1279, 718, 2, 3}, patch);
        panel->EndFrame();
        if (panel->presented() || panel->frame != expected) return 10;
    }

    Panel diagnostic;
    renderer = std::make_unique<tab5::Renderer>(diagnostic, surface);
    if (!drawPattern(*renderer) || diagnostic.bad || diagnostic.submissions != 24) return 13;
    const auto& pixels = diagnostic.frame;
    if (pixels[1279 * 720] != 0xf800 || pixels[0] != 0x07e0 || pixels.back() != 0x001f || pixels[719] != 0 ||
        pixels[716] != 0xffff)
        return 14;
}
