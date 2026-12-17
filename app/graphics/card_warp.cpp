#include "card_warp.h"
#include <widgets/overlay.h>
#include "card_contour.h"
#include <algorithm>
#include <cmath>

namespace tab5 {

using namespace mcui::render;

CardWarp Popup::warp() const
{
    const float p = _motion.value / 1000.f;
    if (!CardWarp::enabled || p <= 0 || p >= 1) return {};
    if (_style.skeleton != Skeleton::Calendar && _style.skeleton != Skeleton::List &&
        _style.skeleton != Skeleton::Preview)
        return {};

    const auto a = _style.source, b = _style.target;
    const float dx        = (b.x + b.width * .5f - a.x - a.width * .5f) / 640.f;
    const float dy        = (b.y + b.height * .5f - a.y - a.height * .5f) / 360.f;
    const bool horizontal = std::abs(dx) > std::abs(dy);
    const float travel    = horizontal ? dx : dy;
    const float strength  = std::min(1.f, std::abs(travel)) * (!horizontal && dy > 0 ? .75f : 1.f);
    // Shape is a function of position, including on an interrupted spring.
    // Both edge offsets vanish with zero slope before the spring overshoots.
    const float gap  = strength * p * (1.f - p) * (1.f - p);
    const float near = p - .85f * gap, far = p + 1.6f * gap;
    const float first = travel < 0 ? far : near, last = travel < 0 ? near : far;
    const float start = horizontal ? a.x + (b.x - a.x) * first : a.y + (b.y - a.y) * first;
    const float end =
        horizontal ? a.Right() + (b.Right() - a.Right()) * last : a.Bottom() + (b.Bottom() - a.Bottom()) * last;
    auto edge = [&](float t) -> CardWarp::Span {
        if (horizontal) return {a.y + (b.y - a.y) * t, a.height + (b.height - a.height) * t};
        return {a.x + (b.x - a.x) * t, a.width + (b.width - a.width) * t};
    };
    CardWarp shape{horizontal, travel < 0, {start, end - start}, edge(near), edge(far)};
#ifdef TAB5_NATIVE_CARD_WARP
    // The native shadow anchors to the destination during the last few
    // pixels of travel. The bend has already fallen below one pixel here.
    if (p >= .99f) return {};
    shape.output = &_layer;
#endif
    return shape;
}

Rect CardWarp::extent() const
{
    const int a = std::floor(axis.start), b = std::ceil(axis.start + axis.size);
    const int c = std::floor(std::min(nearEdge.start, farEdge.start));
    const int d = std::ceil(std::max(nearEdge.start + nearEdge.size, farEdge.start + farEdge.size));
    return horizontal ? Rect{int16_t(a), int16_t(c), int16_t(b - a), int16_t(d - c)}
                      : Rect{int16_t(c), int16_t(a), int16_t(d - c), int16_t(b - a)};
}

Point CardWarp::contentPoint(int x, int y, Rect target) const
{
    const float t   = ((horizontal ? x : y) + .5f - axis.start) / axis.size;
    const auto edge = span(std::clamp(t, 0.f, 1.f));
    const float u   = ((horizontal ? y : x) + .5f - edge.start) / edge.size;
    return {int16_t(target.x + (horizontal ? t : u) * target.width),
            int16_t(target.y + (horizontal ? u : t) * target.height)};
}

bool CardWarp::contains(int x, int y) const
{
    const float pos = (horizontal ? x : y) + .5f - axis.start;
    if (pos < 0 || pos >= axis.size) return false;
    const auto row = CardContour(*this).row(pos, span(pos / axis.size));
    return row.inside((horizontal ? y : x) + .5f) >= 0;
}

}  // namespace tab5
