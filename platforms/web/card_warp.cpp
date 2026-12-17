#include "card_warp.h"
#include <widgets/overlay.h>
#include <mooncake_ui/render/software_rasterizer.h>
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
    return {horizontal, travel < 0, {start, end - start}, edge(near), edge(far)};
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

bool CardWarp::contains(int x, int y, Rect target) const
{
    const auto p = contentPoint(x, y, target);
    const int dx = std::max(0, cardRadius - std::min(p.x - target.x, target.Right() - 1 - p.x));
    const int dy = std::max(0, cardRadius - std::min(p.y - target.y, target.Bottom() - 1 - p.y));
    return dx * dx + dy * dy <= cardRadius * cardRadius;
}

namespace {
// Interpolate the two pairs of premultiplied channels in parallel.
uint32_t mix(uint32_t a, uint32_t b, unsigned weight)
{
    constexpr uint32_t mask = 0x00ff00ff;
    const auto pair         = [&](uint32_t u, uint32_t v) {
        return (((u & mask) * (256 - weight) + (v & mask) * weight + 0x00800080) >> 8) & mask;
    };
    return pair(a, b) | (pair(a >> 8, b >> 8) << 8);
}
}  // namespace

bool CardWarp::draw(Canvas& canvas, uint32_t id, Layer& layer, Rect target, uint8_t opacity) const
{
    const Rect dst = extent();
    const int w = target.width, h = target.height;
    layer.frame.assign(dst.Area(), 0);
    for (int i = 0; i < (horizontal ? dst.width : dst.height); ++i) {
        const float t     = ((horizontal ? dst.x : dst.y) + i + .5f - axis.start) / axis.size;
        const auto edge   = span(std::clamp(t, 0.f, 1.f));
        const int length  = horizontal ? dst.height : dst.width;
        const float start = edge.start - (horizontal ? dst.y : dst.x);
        const int first = std::max(0, int(start)), last = std::min(length, int(std::ceil(start + edge.size)));
        const float scale = (horizontal ? h : w) / edge.size;
        const float along = t * (horizontal ? w : h);
        for (int j = first; j < last; ++j) {
            const float across = (j + .5f - start) * scale;
            // The cached surface has a transparent one-pixel gutter.
            const float x = std::clamp((horizontal ? along : across) + .5f, 0.f, w + 1.f);
            const float y = std::clamp((horizontal ? across : along) + .5f, 0.f, h + 1.f);
            const int ix = std::min(w, int(x)), iy = std::min(h, int(y));
            const auto* p     = layer.source.data() + iy * (w + 2) + ix;
            const unsigned fx = (x - ix) * 256, fy = (y - iy) * 256;
            auto color = mix(mix(p[0], p[1], fx), mix(p[w + 2], p[w + 3], fx), fy);
            if (opacity < 255) color = mix(0, color, opacity);
            layer.frame[horizontal ? j * dst.width + i : i * dst.width + j] = color;
        }
    }
    const auto surface = SurfaceView::FromArgb8888(layer.frame.data(), dst.width, dst.height, dst.width);
    return canvas.BlitSurface(id, surface, {dst.x, dst.y}, ++layer.version);
}

bool Popup::drawWarped(Canvas& canvas, uint32_t id, const Snapshot::Paint& content, CardWarp shape) const
{
    const bool skeleton = _state == Closing || openingSkeleton();
    const auto target   = _style.target;
    if (_layer.source.empty() || skeleton != _layer.skeleton || (!skeleton && !_previews[0].ready())) {
        StaticDisplayList<32> commands;
        auto& list = commands.List();
        Canvas local(list, target, canvas.GetFrameArena());
        if (!local.RoundRect(id, target, cardRadius, Color::FromHex(_style.fill), 1, Color::FromHex(_style.border)))
            return false;
        if (skeleton) {
            if (!drawSkeleton(local, id, target, false, 255)) return false;
        } else {
            if (!local.PushClip({int16_t(target.x + contentInset), int16_t(target.y + contentInset),
                                 int16_t(target.width - 2 * contentInset), int16_t(target.height - 2 * contentInset)}))
                return false;
            const bool ok = _previews[0].draw(local, id + 2, target, {}, 255, _style.fill, content);
            local.PopClip();
            if (!ok) return false;
        }
        const int w = target.width + 2, h = target.height + 2;
        _layer.source.assign(w * h, 0);
        _layer.skeleton = skeleton;
        auto surface    = Surface::FromArgb8888(_layer.source.data(), w, h, w);
        SoftwareRasterizer raster;
        for (size_t i = 0; i < list.Count(); ++i) {
            const auto& cmd = list.Data()[i];
            raster.Draw(surface, {int16_t(target.x - 1), int16_t(target.y - 1)}, cmd.clip, cmd, nullptr);
        }
        raster.FinishSurface(surface);
    }
    return shape.draw(canvas, id, _layer, target, opacity());
}

}  // namespace tab5
