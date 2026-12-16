#pragma once

#include <mooncake_ui/render/canvas.h>
#include <algorithm>

namespace tab5 {

inline bool scrollbar(mcui::render::Canvas& canvas, uint32_t id, mcui::render::Rect box, int height, int offset)
{
    if (height <= box.height) {
        return true;
    }
    int track = box.height - 12;
    int size  = std::max(12, int(track * int64_t(box.height) / height));
    int top   = box.y + 6 + (track - size) * int64_t(offset) / (height - box.height);
    return canvas.RoundRect(id, {int16_t(box.Right() - 10), int16_t(top), 4, int16_t(size)}, 2,
                            mcui::render::Color::FromHex(0x515151));
}

}  // namespace tab5
