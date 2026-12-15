#pragma once

#include <ui/core/renderer.h>
#include <array>
#include <cstring>

namespace tab5 {
namespace render = mcui::render;

// Tab5 panels scan portrait RGB565. A landscape pixel (x, y) lands at (y, 1279 - x).
constexpr int nativeWidth  = ui::screen.height;
constexpr int nativeHeight = ui::screen.width;
constexpr int stripRows    = 32;
constexpr int stripPixels  = ui::screen.width * stripRows;
constexpr int framePixels  = nativeWidth * nativeHeight;

constexpr render::Rect physical(render::Rect area)
{
    return {area.y, static_cast<int16_t>(nativeHeight - area.Right()), area.height, area.width};
}

class Scanout : public ui::Display {
public:
    Scanout()                          = default;
    Scanout(const Scanout&)            = delete;
    Scanout& operator=(const Scanout&) = delete;

    void BeginFrame(const render::Rect&) final
    {
        ok_ = drain();
    }

    void Present(const render::Rect& area, const render::Surface& src) final
    {
        if (!ok_) return;
        if (!frame_ || !ui::screen.Contains(area) || area.height > stripRows || !src.Valid() ||
            src.format != render::PixelFormat::kRgb565 || src.width != area.width || src.height != area.height) {
            ok_ = false;
            return;
        }

        const auto target = physical(area);
        if (accelerated_) {
            const auto slot = next_;
            if (!ready(slot)) {
                ok_ = false;
                return;
            }
            // WaitSurfaceReady cannot cancel a raster write. Keep the two in-flight DMA
            // buffers separate so even a missing interrupt leaves their contents intact.
            auto* pixels        = buffers_[slot];
            const auto rowBytes = area.width * sizeof(uint16_t);
            if (src.EffectiveStrideBytes() == static_cast<int>(rowBytes)) {
                std::memcpy(pixels, src.BytesData(), rowBytes * area.height);
            } else {
                for (int y = 0; y < area.height; ++y) std::memcpy(pixels + y * area.width, src.RowBytes(y), rowBytes);
            }
            if (start(slot, pixels, target)) {
                pending_[slot] = true;
                next_          = 1 - slot;
                return;
            }
            // A rejected submission owns no buffer. Retire all earlier writes before
            // switching the scanout to CPU access, even for disjoint rectangles.
            accelerated_ = false;
            if (!drain()) {
                ok_ = false;
                return;
            }
        }

        const size_t stride = src.EffectiveStrideBytes() / 2;
        const auto* first   = src.RowPtr(0);
        for (int row = 0; row < target.height; ++row) {
            auto* out      = frame_ + (target.y + row) * nativeWidth + target.x;
            const auto* in = first + area.width - 1 - row;
            for (int x = 0; x < target.width; ++x) out[x] = in[x * stride];
        }
        ok_ = sync(target.y, target.height);
    }

    void EndFrame() final
    {
        if (ok_) ok_ = drain();
    }

    bool presented() const final
    {
        return ok_ && !pending_[0] && !pending_[1];
    }

protected:
    // The platform retains the frame and both optional strip buffers until drain succeeds.
    void configure(uint16_t* frame, uint16_t* first = nullptr, uint16_t* second = nullptr)
    {
        frame_       = frame;
        buffers_     = {first, second};
        accelerated_ = first && second;
    }

    bool drain()
    {
        const bool first = ready(0);
        return ready(1) && first;
    }

    virtual bool start(int slot, const uint16_t* pixels, render::Rect target) = 0;
    virtual bool wait(int slot)                                               = 0;
    virtual bool sync(int firstRow, int rows)                                 = 0;

private:
    bool ready(int slot)
    {
        if (pending_[slot] && !wait(slot)) return false;
        pending_[slot] = false;
        return true;
    }

    uint16_t* frame_ = nullptr;
    std::array<uint16_t*, 2> buffers_{};
    std::array<bool, 2> pending_{};
    int next_         = 0;
    bool accelerated_ = false;
    bool ok_          = false;
};
}  // namespace tab5
