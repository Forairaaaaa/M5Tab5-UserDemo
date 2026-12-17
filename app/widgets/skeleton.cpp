#include "overlay.h"
#include <graphics/theme.h>
#include <algorithm>

namespace tab5 {

using namespace mcui::render;

bool Popup::drawSkeleton(Canvas& canvas, uint32_t id, Rect box, bool secondary, int alpha) const
{
    // Each card reserves a separate range for its placeholders, including both GPIO groups.
    uint32_t key = id * 32;
    bool ok      = true;
    // Coordinates are percentages of the moving card. Keep even small blocks inside its rounded corners.
    auto block = [&](int x, int y, int w, int h, int tint = 30) {
        const int left   = std::max(contentInset, box.width * x / 100);
        const int top    = std::max(contentInset, box.height * y / 100);
        const int width  = std::min(box.width - contentInset, box.width * (x + w) / 100) - left;
        const int height = std::min(box.height - contentInset, box.height * (y + h) / 100) - top;
        if (width <= 0 || height <= 0) return;
        const Rect rect{int16_t(box.x + left), int16_t(box.y + top), int16_t(width), int16_t(height)};
        auto color = Color::FromHex(0xffffff);
        color.a    = tint * alpha / 255;
        ok &= canvas.RoundRect(key++, rect, std::min({width / 2, height / 2, box.height / 24}), color);
    };

    switch (_style.skeleton) {
        case Skeleton::Dialog:
            block(7, 16, 64, 9, 54);
            block(7, 37, 51, 6);
            block(7, 64, 41, 23);
            block(52, 64, 41, 23, 48);
            break;
        case Skeleton::Fields:
            block(6, 23, 22, 6, 48);
            block(33, 18, 62, 15);
            block(6, 47, 27, 6, 48);
            block(39, 42, 56, 15);
            block(5, 67, 90, 23, 20);
            break;
        case Skeleton::Calendar:
            block(43, 4, 14, 3, 46);
            block(4, 13, 20, 11);
            block(26, 13, 30, 11);
            block(4, 28, 52, 65, 16);
            for (int i = 0; i < 3; ++i) block(64 + 11 * i, 14, 8, 61, 16);
            block(62, 45, 34, 11);
            block(62, 81, 34, 12, 48);
            break;
        case Skeleton::List:
            block(34, 5, 32, 4, 46);
            for (int i = 0; i < 6; ++i) block(8, 20 + 13 * i, 76 - i % 3 * 13, 5);
            break;
        case Skeleton::Grid:
            block(18, 6, 24, 14);
            block(58, 6, 24, 14);
            block(5, 28, 90, 66, 20);
            break;
        case Skeleton::Pins:
            // One block per pin keeps both groups within the moving-card budget.
            if (secondary) {
                block(5, 4, 14, 4, 46);
                block(83, 4, 12, 3);
                for (int i = 0; i < 7; ++i) {
                    const int y = 12 + i * 88 / 7;
                    block(5, y, 41, 7);
                    block(54, y, 41, 7);
                }
            } else {
                block(9, 5, 31, 4, 46);
                block(70, 5, 21, 3);
                for (int i = 0; i < 5; ++i) block(9, 16 + i * 83 / 5, 82, 10);
            }
            break;
        case Skeleton::Console:
            block(4, 4, 92, 76, 22);
            block(46, 84, 48, 11, 48);
            break;
        case Skeleton::Audio:
        case Skeleton::Stereo: {
            const bool stereo = _style.skeleton == Skeleton::Stereo;
            if (stereo) {
                block(4, 12, 36, 76);
                block(44, 12, 36, 76);
            } else {
                block(6, 13, 59, 74);
            }
            const int radius = std::min(box.height / 5, box.width / (stereo ? 18 : 10));
            const int cx     = box.x + box.width * (stereo ? 90 : 84) / 100;
            const Rect button{int16_t(cx - radius), int16_t(box.y + box.height / 2 - radius), int16_t(2 * radius),
                              int16_t(2 * radius)};
            auto color = Color::FromHex(0xffffff);
            color.a    = 48 * alpha / 255;
            ok &= canvas.RoundRect(key, button, radius, color);
            break;
        }
        case Skeleton::Preview:
#ifdef TAB5_CARD_WARP
            // The preview opens on a dark viewfinder. Keep its well when the caption drops away.
            if (CardWarp::enabled) {
                const int16_t inset = std::max(1, box.height / 24);
                const Rect view{int16_t(box.x + inset), int16_t(box.y + inset), int16_t(box.width - 2 * inset),
                                int16_t(box.height - 2 * inset)};
                auto color = theme::viewfinder;
                color.a    = alpha;
                return canvas.RoundRect(key, view, cardRadius - inset, color);
            }
#endif
            block(3, 4, 94, 92, 22);
            break;
    }
    return ok;
}

}  // namespace tab5
