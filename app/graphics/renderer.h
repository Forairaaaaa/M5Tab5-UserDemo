#pragma once

#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/frame_arena.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <array>

namespace tab5 {
namespace render = mcui::render;

inline constexpr render::Rect screen{0, 0, 1280, 720};

class Display : public render::IDisplayBackend {
public:
    render::DisplayCaps Caps() const override
    {
        return {screen.width, screen.height};
    }
    // Presentation errors cannot be returned through IDisplayBackend::Present.
    virtual bool presented() const = 0;
};

// Allocate with the application, outside the UI task's stack. The backend owns the surfaces.
class Renderer {
public:
    Renderer(Display& display, render::Surface primary, render::Surface secondary = {})
        : display_(display),
          current_(first_.commands.data(), capacity, first_.index.data(), slots),
          compositor_(display, raster_,
                      {
                          .mode                    = primary.height == screen.height ? render::RenderMode::kDirectBuffer
                                                                                     : render::RenderMode::kPartialStrip,
                          .primary_surface         = primary,
                          .secondary_surface       = secondary,
                          .prev_cmd_storage        = second_.commands.data(),
                          .prev_cmd_capacity       = capacity,
                          .clear_color             = render::Color::FromHex(0xffffff),
                          .prev_cmd_index_slots    = second_.index.data(),
                          .prev_cmd_index_capacity = slots,
                      })
    {
        invalidate();
    }

    void invalidate()
    {
        compositor_.InvalidateAll();
    }

    template <typename Draw>
    bool frame(Draw&& draw)
    {
        // An idle submit can leave the previous list in place. Follow the actual
        // command storage on swap so the previous frame's external strings stay live.
        auto& slot = current_.Data() == first_.commands.data() ? first_ : second_;
        slot.arena.Reset();
        current_.Clear();
        render::Canvas canvas(current_, screen, &slot.arena);
        if (!draw(canvas) || canvas.TruncatedTextCount() || canvas.IgnoredTransformCount()) {
            invalidate();
            stats_ = {.status = render::RenderStatus::kScratchExhausted};
            return false;
        }
        stats_ = compositor_.RenderFrameSwap(current_);
        if (stats_.status == render::RenderStatus::kIdle) return true;
        if (stats_.status != render::RenderStatus::kOk || !display_.presented()) {
            invalidate();
            return false;
        }
        return true;
    }

    const render::FrameStats& stats() const
    {
        return stats_;
    }

private:
    static constexpr size_t capacity = 512;
    static constexpr size_t slots    = render::DisplayList::RecommendedIndexCapacity(capacity);
    struct Frame {
        std::array<render::DrawCmd, capacity> commands;
        std::array<int32_t, slots> index;
        std::array<std::byte, 16384> text;
        render::FrameArena arena{text.data(), text.size()};
    };

    Display& display_;
    Frame first_, second_;
    render::DisplayList current_;
    render::SoftwareRasterizer raster_;
    render::Compositor compositor_;
    render::FrameStats stats_{};
};
}  // namespace tab5
