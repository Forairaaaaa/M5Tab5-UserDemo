#include "warp_work.h"
#include "warp_rows.h"
#include <graphics/card_contour.h>
#include <graphics/renderer.h>
#include <graphics/theme.h>
#include <widgets/overlay.h>
#include <cstring>
#include <new>

namespace tab5 {
namespace {
using namespace mcui::render;

// Keep both interpolation passes in the panel's native format. The unused
// bits between channels hold the five fractional bits of the weight.
inline uint16_t mix(uint32_t a, uint32_t b, unsigned weight)
{
    constexpr uint32_t mask = 0x07e0f81f;
    a                       = (a | (a << 16)) & mask;
    b                       = (b | (b << 16)) & mask;
    const auto value        = ((a * (32 - weight) + b * weight + 0x02008010u) >> 5) & mask;
    return uint16_t(value | (value >> 16));
}

unsigned coverage(float distance)
{
    return unsigned(std::clamp(distance + .5f, 0.f, 1.f) * 32 + .5f);
}

// For each pair of adjacent rows, keep just the x coordinates where
// either row changes. Only an interval's last pixel needs an x blend.
struct Run {
    uint16_t end, top, bottom;
};
struct SkeletonMap {
    std::unique_ptr<Run[]> runs;
    std::unique_ptr<int[]> offsets;
    Rect target{};
    uint32_t fill = 0;

    void pack(const uint16_t* source, Rect box, uint32_t color)
    {
        const int w = box.width, h = box.height;
        std::unique_ptr<int[]> index(new (std::nothrow) int[h - 1]);
        if (!index) return;
        auto encode = [&](Run* data) {
            int count = 0;
            for (int y = 0; y < h - 1; ++y) {
                index[y]        = count;
                const auto* row = source + y * w;
                for (int x = 0; x < w;) {
                    const auto a = row[x], b = row[x + w];
                    while (++x < w && row[x] == a && row[x + w] == b) {
                    }
                    if (data) data[count] = {uint16_t(x), a, b};
                    ++count;
                }
            }
            return count;
        };
        std::unique_ptr<Run[]> data(new (std::nothrow) Run[encode(nullptr)]);
        if (!data) return;
        encode(data.get());
        offsets = std::move(index);
        runs    = std::move(data);
        target  = box;
        fill    = color;
    }
};

SkeletonMap& placeholder(Skeleton kind)
{
    static SkeletonMap calendar, list;
    return kind == Skeleton::Calendar ? calendar : list;
}

template <bool Horizontal, bool Viewfinder = false>
void paint(const CardWarp& shape, uint16_t* pixels, const SkeletonMap* map, const PopupStyle& style, WarpRows* spans,
           int opacity, int start, int end)
{
    static_assert(!Horizontal || Viewfinder);
    const Rect dst = shape.extent();
    auto* lines    = spans ? spans->lines.get() : nullptr;
    const int w = style.target.width, h = style.target.height;
    const auto fill      = Color::FromHex(style.fill).ToRgb565();
    const auto border    = Color::FromHex(style.border).ToRgb565();
    const int inset      = Viewfinder ? 20 : 4;
    const auto well      = theme::viewfinder.ToRgb565();
    const int origin     = Horizontal ? dst.y : dst.x;
    constexpr int stride = Horizontal ? screen.width : 1;
    const int across = Horizontal ? h : w, along = Horizontal ? w : h;
    const CardContour contour(shape);
    for (int i = start; i < end; ++i) {
        if constexpr (Horizontal) {
            if (spans) spans->columns[i] = {};
        } else if (lines) {
            lines[i].count = 0;
        }
        const float pos = i + .5f - shape.axis.start;
        const float t   = std::clamp(pos / shape.axis.size, 0.f, 1.f);
        const auto edge = shape.span(t);
        const auto row  = contour.row(pos, edge);
        const int first = std::max(origin, int(row.left)), last = int(std::ceil(row.right));
        const float a         = std::clamp(t * along - .5f, 0.f, along - 1.f);
        const int base        = std::min(along - 2, int(a));
        const unsigned weight = unsigned((a - base) * 32);
        const Run* runs       = nullptr;
        if constexpr (!Viewfinder) runs = map->runs.get() + map->offsets[base];
        auto* out = pixels + (Horizontal ? i : i * screen.width);

        // Only the perimeter needs distance, border and opacity arithmetic.
        const int margin = inset + 1;
        const bool solid = opacity == 32 && row.depth >= 1.5f && last - first > 2 * margin;
        int lo           = solid ? first + margin : last;
        int hi           = solid ? last - margin : last;
        if (solid && row.depth < row.a.contact) lo = std::min(last, std::max(lo, int(std::ceil(row.a.center))));
        if (solid && row.depth < row.b.contact) hi = std::min(hi, int(row.b.center));
        hi                = std::max(lo, hi);
        const float scale = across / edge.size;
        const int step    = int(scale * 65536.f + .5f);
        int u             = int(((first + .5f - edge.start) * scale - .5f) * 65536.f);
        auto sample       = [&](int coord) {
            if constexpr (Viewfinder) return well;
            const int cross = coord >> 16;
            while (runs->end <= cross) ++runs;
            const auto a = runs->top, b = runs->bottom;
            if (cross + 1 < runs->end) return a == b ? a : mix(a, b, weight);
            const unsigned fraction = (coord >> 11) & 31;
            return mix(mix(a, runs[1].top, fraction), mix(b, runs[1].bottom, fraction), weight);
        };
        auto rim = [&](int begin, int stop) {
            for (int j = begin; j < stop; ++j, u += step) {
                const float depth = row.inside(j + .5f);
                if (depth <= -.5f) continue;
                uint16_t color = fill;
                if (depth > inset - .5f) {
                    color = sample(std::clamp(u, 0, ((across - 1) << 16) - 1));
                    if (depth < inset + .5f) color = mix(fill, color, coverage(depth - inset));
                }
                if (depth < 1.5f) color = mix(border, color, coverage(depth - 1));
                const unsigned alpha = (coverage(depth) * opacity + 16) >> 5;
                auto& pixel          = out[j * stride];
                pixel                = alpha == 32 ? color : mix(pixel, color, alpha);
            }
        };
        auto solidSpan = [&](int j, int n, uint16_t color) {
            if constexpr (Horizontal) {
                if (spans && color == well && n > 0) {
                    spans->columns[i] = {int16_t(j), int16_t(j + n)};
                    return;
                }
                for (int k = 0; k < n; ++k) out[(j + k) * stride] = color;
            } else {
                if (lines && n >= 20 && lines[i].count < int(std::size(lines[i].spans))) {
                    auto& line               = lines[i];
                    line.spans[line.count++] = {int16_t(j), int16_t(j + n), color};
                } else
                    WarpRows::fill(out + j, n, color);
            }
        };
        // On straight sides only the two antialiased edges need sampling.
        if (solid && row.depth >= row.a.contact) {
            rim(first, first + 2);
            solidSpan(first + 2, inset - 3, fill);
            u += (inset - 3) * step;
            rim(first + inset - 1, lo);
        } else {
            rim(first, lo);
        }
        if (row.depth <= inset - .5f) {
            solidSpan(lo, hi - lo, fill);
            u += (hi - lo) * step;
        } else if (row.depth <= inset + .5f) {
            rim(lo, hi);
        } else if constexpr (Viewfinder) {
            solidSpan(lo, hi - lo, well);
        } else {
            for (int j = lo; j < hi;) {
                while (int(runs->end) <= (u >> 16)) ++runs;
                const int boundary = (runs->end - 1) << 16;
                if (u < boundary) {
                    const int n = std::min(hi - j, 1 + (boundary - 1 - u) / step);
                    u += n * step;
                    solidSpan(j, n, runs->top == runs->bottom ? runs->top : mix(runs->top, runs->bottom, weight));
                    j += n;
                } else {
                    out[j * stride] = sample(u);
                    ++j;
                    u += step;
                }
            }
        }
        if (solid && row.depth >= row.b.contact) {
            rim(hi, last - inset + 1);
            solidSpan(last - inset + 1, inset - 3, fill);
            u += (inset - 3) * step;
            rim(last - 2, last);
        } else {
            rim(hi, last);
        }
    }
}
}  // namespace

// Each column contributes one solid interval to the viewfinder. Sweep
// only changes at the two ends to turn it into horizontal strip fills.
void WarpRows::transpose(Rect box)
{
    for (int y = box.y; y < box.Bottom(); ++y) lines[y].count = 0;
    Column previous{};
    for (int x = box.x; x <= box.Right(); ++x) {
        const auto next = x < box.Right() ? columns[x] : Column{};
        auto difference = [](Column a, Column b, auto visit) {
            for (int y = a.top; y < std::min(a.bottom, b.top); ++y) visit(y);
            for (int y = std::max(a.top, b.bottom); y < a.bottom; ++y) visit(y);
        };
        difference(previous, next, [&](int y) {
            auto& line                     = lines[y];
            line.spans[line.count - 1].end = x;
        });
        difference(next, previous, [&](int y) {
            auto& line = lines[y];
            // The current well is convex. Flush earlier spans if a future
            // contour ever exceeds the row budget.
            if (line.count == int(std::size(line.spans))) {
                for (const auto& span : line.spans)
                    fill(scratch + y * screen.width + span.x, span.end - span.x, span.color);
                line.count = 0;
            }
            line.spans[line.count++] = {int16_t(x), int16_t(x), theme::viewfinder.ToRgb565()};
        });
        previous = next;
    }
}

void WarpRows::draw(const render::Surface& dst, render::Point origin, render::Rect clip) const
{
    const int right = clip.Right();
    for (int y = clip.y; y < clip.Bottom(); ++y) {
        const int offset = y * screen.width;
        auto* out        = dst.RowPtr(y - origin.y) + (clip.x - origin.x);
        int x            = clip.x;
        auto copy        = [&](const uint16_t* from, int end) {
            if (end > x) {
                std::memcpy(out + (x - clip.x), from + offset + x, (end - x) * 2);
                x = end;
            }
        };
        if (fused && (y < shadow.y || y >= shadow.Bottom() || clip.x >= shadow.Right() || right <= shadow.x)) {
            copy(home, right);
            continue;
        }
        if (fused) copy(home, shadow.x);
        if (y >= card.y && y < card.Bottom()) {
            const auto& row = lines[y];
            for (int i = 0; i < row.count; ++i) {
                const auto& span = row.spans[i];
                if (span.end <= x) continue;
                if (span.x >= right) break;
                copy(scratch, span.x);
                const int end = std::min<int>(span.end, right);
                fill(out + (x - clip.x), end - x, span.color);
                x = end;
            }
        }
        copy(scratch, fused ? std::min<int>(right, shadow.Right()) : right);
        if (fused) copy(home, right);
    }
}

bool Popup::deferPreview(Canvas& canvas, const Snapshot::Paint& content) const
{
    auto* rows = Renderer::warpRows();
    if (!rows || _previews[0].ready()) return false;
    // The launch frame contains no preview. Send it first, then freeze
    // the controls on this same UI task while the display changes pages.
    rows->preview = [this, &canvas, content] { _previews[0].freeze(canvas, _style.target, _style.fill, content); };
    return true;
}

void Popup::prepareSkeleton(PopupStyle style)
{
    // Rasterize only the static layout. This worker never touches a panel,
    // its preview, the frame arena, or any devices.
    using Commands    = StaticDisplayList<16>;
    const auto target = style.target;
    auto commands     = std::unique_ptr<Commands>(new (std::nothrow) Commands);
    if (!commands) return;
    auto& list = commands->List();
    Canvas body(list, target);
    Popup card;
    card._style = style;
    if (!card.drawSkeleton(body, 1, target, false, 255)) return;
    if (auto pixels = Snapshot::rasterize(list, target, style.fill))
        placeholder(style.skeleton).pack(pixels.get(), target, style.fill);
}

bool Popup::drawWarped(Canvas& canvas, uint32_t id, const Snapshot::Paint&, CardWarp shape) const
{
    auto* spans     = Renderer::warpRows();
    const int alpha = (opacity() * 32 + 127) / 255;
    const auto box  = shape.extent();
    if (_style.skeleton == Skeleton::Preview) {
        // The empty viewfinder is uniform. Once both ends match, fill the
        // concentric rounded rectangles in consecutive rows of PSRAM.
        if (shape.horizontal && shape.straight()) shape = {false, false, shape.nearEdge, shape.axis, shape.axis};
        if (shape.horizontal) {
            WarpWork::split(box.x, box.Right(), 64, [&](int start, int end) {
                paint<true, true>(shape, _layer.pixels, nullptr, _style, spans, alpha, start, end);
            });
            if (spans) spans->transpose(box);
        } else {
            WarpWork::split(box.y, box.Bottom(), 1, [&](int start, int end) {
                paint<false, true>(shape, _layer.pixels, nullptr, _style, spans, alpha, start, end);
            });
        }
    } else {
        const auto& map = placeholder(_style.skeleton);
        if (!map.runs || shape.horizontal || map.target.width != _style.target.width ||
            map.target.height != _style.target.height || map.fill != _style.fill)
            return false;
        WarpWork::split(box.y, box.Bottom(), 1, [&](int start, int end) {
            paint<false>(shape, _layer.pixels, &map, _style, spans, alpha, start, end);
        });
    }
    const auto view =
        SurfaceView::FromRgb565(_layer.pixels + box.y * screen.width + box.x, box.width, box.height, screen.width);
    if (spans) {
        spans->source  = static_cast<const uint16_t*>(view.data);
        spans->card    = box;
        spans->id      = id;
        spans->version = _layer.version + 1;
    }
    return canvas.BlitSurface(id, view, {box.x, box.y}, ++_layer.version);
}
}  // namespace tab5
