#include "warp_work.h"
#include <graphics/card_contour.h>
#include <graphics/renderer.h>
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

void fillSpan(uint16_t* out, int n, uint16_t color)
{
    if (n <= 0) return;
    if (uintptr_t(out) & 2) {
        *out++ = color;
        --n;
    }
    const uint32_t pair = color | (uint32_t(color) << 16);
    out                 = static_cast<uint16_t*>(__builtin_assume_aligned(out, 4));
    for (; n >= 2; n -= 2, out += 2) std::memcpy(out, &pair, sizeof(pair));
    if (n) *out = color;
}

// A solid 9x9 patch covers all bilinear samples in an 8x8 tile.
// Merge adjacent tiles along the scan direction of the moving card.
using Run          = CardWarp::Layer::Run;
constexpr int tile = 8;
std::unique_ptr<Run[]> classify(const uint16_t* source, Rect target, bool horizontal)
{
    const int w = target.width, h = target.height;
    if (w % 2) return {};
    const int cols = (w + tile - 1) / tile, rows = (h + tile - 1) / tile;
    std::unique_ptr<Run[]> runs(new (std::nothrow) Run[cols * rows]{});
    if (!runs) return {};
    for (int y = (h - 1) / tile - 1; y >= 0; --y) {
        for (int x = (w - 1) / tile - 1; x >= 0; --x) {
            const auto* p       = source + y * tile * w + x * tile;
            const uint16_t c    = *p;
            const uint32_t pair = c | (uint32_t(c) << 16);
            int v               = 0;
            for (; v <= tile; ++v, p += w) {
                uint32_t a[4];
                std::memcpy(a, __builtin_assume_aligned(p, 4), sizeof(a));
                if (a[0] != pair || a[1] != pair || a[2] != pair || a[3] != pair || p[8] != c) break;
            }
            if (v <= tile) continue;
            auto* run  = runs.get() + (horizontal ? x * rows + y : y * cols + x);
            run->color = c;
            run->end   = run[1].end && run[1].color == c ? run[1].end : ((horizontal ? y : x) + 1) * tile;
        }
    }
    return runs;
}

// Keep only mixed tiles of the three immutable placeholders. A solid tile
// needs just its run entry. An edge tile includes the bilinear sampling halo.
constexpr int side = tile + 1;
struct SkeletonMap {
    std::unique_ptr<Run[]> runs;
    std::unique_ptr<uint16_t[]> patches;
    Rect target{};
    uint32_t fill   = 0;
    uint16_t center = 0;
    bool horizontal = false;

    void pack(const uint16_t* source, Rect box, uint32_t color, bool sideways)
    {
        auto index = classify(source, box, sideways);
        if (!index) return;
        const int w = box.width, h = box.height;
        const int cols = (w + tile - 1) / tile, rows = (h + tile - 1) / tile;
        int count = 0;
        for (int i = 0; i < rows * cols; ++i) count += !index[i].end;
        std::unique_ptr<uint16_t[]> data(new (std::nothrow) uint16_t[count * side * side]);
        if (!data) return;
        int id = 0;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                auto& run = index[sideways ? x * rows + y : y * cols + x];
                if (run.end) continue;
                auto* patch = data.get() + id * side * side;
                run.color   = id++;
                const int n = std::min(side, w - x * tile);
                for (int k = 0; k < side && y * tile + k < h; ++k)
                    std::memcpy(patch + k * side, source + (y * tile + k) * w + x * tile, n * 2);
            }
        }
        runs       = std::move(index);
        patches    = std::move(data);
        target     = box;
        fill       = color;
        center     = source[h / 3 * w + w / 2];
        horizontal = sideways;
    }
};

SkeletonMap& placeholder(Skeleton kind)
{
    static SkeletonMap calendar, list, camera;
    return kind == Skeleton::Calendar ? calendar : kind == Skeleton::List ? list : camera;
}

template <bool Horizontal>
void paint(const CardWarp& shape, uint16_t* pixels, const uint16_t* source, const Run* index, const SkeletonMap* map,
           const PopupStyle& style, int opacity, int start, int end)
{
    const Rect dst = shape.extent();
    const int w = style.target.width, h = style.target.height;
    const auto fill      = Color::FromHex(style.fill).ToRgb565();
    const auto border    = Color::FromHex(style.border).ToRgb565();
    const int inset      = style.skeleton == Skeleton::Preview ? 20 : 4;
    const int origin     = Horizontal ? dst.y : dst.x;
    constexpr int stride = Horizontal ? screen.width : 1;
    const int across = Horizontal ? h : w, along = Horizontal ? w : h;
    const CardContour contour(shape);
    // The sideways viewfinder is mostly one color. Write the common interior
    // in memory order, then skip only runs proven to match its exact color.
    Rect flat{};
    uint16_t flatColor = 0;
    if (Horizontal && opacity == 32) {
        flat = shape.slice(dst.x).Intersect(shape.slice(dst.Right()));
        flat.x += 2 * cardRadius;
        flat.width -= 4 * cardRadius;
        flat.y += inset + 2;
        flat.height -= 2 * (inset + 2);
        flat      = flat.Intersect({int16_t(start), 0, int16_t(end - start), screen.height});
        flatColor = map ? map->center : source[h / 3 * w + w / 2];
        if (!flat.Empty()) {
            for (int y = flat.y; y < flat.Bottom(); ++y)
                fillSpan(pixels + y * screen.width + flat.x, flat.width, flatColor);
        }
    }
    for (int i = start; i < end; ++i) {
        const float pos = i + .5f - shape.axis.start;
        const float t   = std::clamp(pos / shape.axis.size, 0.f, 1.f);
        const auto edge = shape.span(t);
        const auto row  = contour.row(pos, edge);
        const int first = std::max(origin, int(row.left)), last = int(std::ceil(row.right));
        const float a         = std::clamp(t * along - .5f, 0.f, along - 1.f);
        const int base        = std::min(along - 2, int(a));
        const unsigned weight = unsigned((a - base) * 32);
        const auto* line      = source ? source + (Horizontal ? base : base * w) : nullptr;
        const Run* runs       = index;
        if (runs) runs += (base / tile) * ((across + tile - 1) / tile);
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
            int pitch = w;
            const uint16_t* p;
            const int cross = coord >> 16;
            if (map) {
                const Run run = runs[cross / tile];
                if (run.end) return run.color;
                const int x = (Horizontal ? base : cross) % tile;
                const int y = (Horizontal ? cross : base) % tile;
                p           = map->patches.get() + run.color * side * side + y * side + x;
                pitch       = side;
            } else {
                p = line + cross * (Horizontal ? w : 1);
            }
            const auto c = p[0];
            if (c == p[1] && c == p[pitch] && c == p[pitch + 1]) return c;
            const unsigned fraction = (coord >> 11) & 31;
            const unsigned x        = Horizontal ? weight : fraction;
            const unsigned y        = Horizontal ? fraction : weight;
            return mix(mix(c, p[1], x), mix(p[pitch], p[pitch + 1], x), y);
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
        const bool prefilled = Horizontal && i >= flat.x && i < flat.Right();
        auto solidSpan       = [&](int j, int n, uint16_t color) {
            if constexpr (Horizontal) {
                if (prefilled && color == flatColor && j < flat.Bottom() && j + n > flat.y) {
                    const int tail = j + n;
                    for (; j < flat.y; ++j) out[j * stride] = color;
                    j = flat.Bottom();
                    n = tail - j;
                }
                for (int k = 0; k < n; ++k) out[(j + k) * stride] = color;
            } else {
                fillSpan(out + j, n, color);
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
        } else {
            for (int j = lo; j < hi;) {
                const auto run = runs ? runs[(u >> 16) / tile] : Run{};
                if (run.end) {
                    const int n = std::min(hi - j, 1 + ((int(run.end) << 16) - 1 - u) / step);
                    u += n * step;
                    solidSpan(j, n, run.color);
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

bool Popup::drawWarped(Canvas& canvas, uint32_t id, const Snapshot::Paint& content, CardWarp shape) const
{
    const bool skeleton    = _state == Closing || openingSkeleton();
    const Rect target      = _style.target;
    const uint16_t* source = nullptr;
    const Run* index       = nullptr;
    SkeletonMap* map       = nullptr;
    if (skeleton) {
        auto& entry = placeholder(_style.skeleton);
        auto r      = entry.target;
        if (!entry.runs || r.width != target.width || r.height != target.height || entry.fill != _style.fill ||
            entry.horizontal != shape.horizontal) {
            Snapshot image;
            const auto* pixels = image.freeze(canvas, target, _style.fill, [&](Canvas& body, Rect box) {
                return drawSkeleton(body, id, box, false, 255);
            });
            if (!pixels) return false;
            entry = {};
            entry.pack(pixels, target, _style.fill, shape.horizontal);
            if (!entry.runs) return false;
        }
        map   = &entry;
        index = entry.runs.get();
    } else {
        const bool rebuild = !_previews[0].ready() || !_layer.classified;
        source             = _previews[0].freeze(canvas, target, _style.fill, content);
        if (!source) return false;
        if (rebuild) {
            _layer.runs       = classify(source, target, shape.horizontal);
            _layer.classified = true;
        }
        index = _layer.runs.get();
    }
    const int alpha = (opacity() * 32 + 127) / 255;
    const auto box  = shape.extent();
    if (shape.horizontal) {
        WarpWork::split(box.x, box.Right(), 64, [&](int start, int end) {
            paint<true>(shape, _layer.pixels, source, index, map, _style, alpha, start, end);
        });
    } else {
        WarpWork::split(box.y, box.Bottom(), 1, [&](int start, int end) {
            paint<false>(shape, _layer.pixels, source, index, map, _style, alpha, start, end);
        });
    }
    const auto view =
        SurfaceView::FromRgb565(_layer.pixels + box.y * screen.width + box.x, box.width, box.height, screen.width);
    return canvas.BlitSurface(id, view, {box.x, box.y}, ++_layer.version);
}
}  // namespace tab5
