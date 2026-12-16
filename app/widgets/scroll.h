#pragma once

#include <mooncake_ui/render/canvas.h>
#include <algorithm>

namespace tab5 {

inline bool scrollbar(mcui::render::Canvas& canvas, uint32_t id, mcui::render::Rect box, int height, int offset,
                      int endInset = 6)
{
    const int track = box.height - 2 * endInset;
    if (height <= box.height || track < 12) {
        return true;
    }
    const int size = std::max(12, int(track * int64_t(box.height) / height));
    const int top  = box.y + endInset + (track - size) * int64_t(offset) / (height - box.height);
    return canvas.RoundRect(id, {int16_t(box.Right() - 10), int16_t(top), 4, int16_t(size)}, 2,
                            mcui::render::Color::FromHex(0x515151));
}

}  // namespace tab5
