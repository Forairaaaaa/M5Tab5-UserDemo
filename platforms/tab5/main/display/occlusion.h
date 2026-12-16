#pragma once

#include <graphics/renderer.h>

namespace tab5 {

// A single opaque preview usually covers most of the damaged strip. Mooncake
// UI culls whole strips. Also skip the covered part of a strip at its edges.
class Occlusion {
public:
    void prepare(const render::DisplayList& list)
    {
        _cover = nullptr;
        _area  = {};
        for (size_t i = 1; i < list.Count(); ++i) {
            const auto& cmd = list.Data()[i];
            if (cmd.alpha_mask || cmd.blend_mode > render::BlendMode::kSrc) continue;
            auto bounds = cmd.bounds;
            if (cmd.type == render::CmdType::kRoundRect) {
                const auto& shape = cmd.payload.round_rect;
                if (cmd.color.a != 255 || (shape.border_width && shape.border_color.a != 255)) continue;
                // Use the middle only. Keep the entire antialiased border.
                const int inset = std::max<int>(shape.radius, 1);
                if (bounds.height <= 2 * inset || bounds.width <= 2) continue;
                bounds = {int16_t(bounds.x + 1), int16_t(bounds.y + inset), int16_t(bounds.width - 2),
                          int16_t(bounds.height - 2 * inset)};
            } else if (cmd.type != render::CmdType::kBlitSurface || !cmd.opaque) {
                continue;
            }
            const auto area = bounds.Intersect(cmd.clip);
            if (area.Area() >= 64 * 64 && area.Area() > _area.Area()) {
                _area  = area;
                _cover = &cmd;
            }
        }
    }

    template <typename Draw>
    void draw(const render::DrawCmd& cmd, render::Rect clip, Draw paint) const
    {
        if (!_cover || cmd.z_layer != _cover->z_layer || &cmd >= _cover || !_area.Intersects(clip)) {
            paint(clip);
            return;
        }
        const auto cut = _area.Intersect(clip);
        if (clip.y < cut.y) paint({clip.x, clip.y, clip.width, int16_t(cut.y - clip.y)});
        if (clip.x < cut.x) paint({clip.x, cut.y, int16_t(cut.x - clip.x), cut.height});
        if (clip.Right() > cut.Right()) paint({cut.Right(), cut.y, int16_t(clip.Right() - cut.Right()), cut.height});
        if (clip.Bottom() > cut.Bottom())
            paint({clip.x, cut.Bottom(), clip.width, int16_t(clip.Bottom() - cut.Bottom())});
    }

private:
    const render::DrawCmd* _cover = nullptr;
    render::Rect _area;
};
}  // namespace tab5
