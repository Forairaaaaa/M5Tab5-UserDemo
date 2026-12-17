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
                std::memcpy(a, p, sizeof(a));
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

template <bool Horizontal>
void paint(const CardWarp& shape, uint16_t* pixels, const uint16_t* source, const PopupStyle& style, int opacity)
{
    const Rect dst = shape.extent();
    const int w = style.target.width, h = style.target.height;
    const auto fill      = Color::FromHex(style.fill).ToRgb565();
    const auto border    = Color::FromHex(style.border).ToRgb565();
    const int inset      = style.skeleton == Skeleton::Preview ? 20 : 4;
    const int origin     = Horizontal ? dst.y : dst.x;
    const int start      = Horizontal ? dst.x : dst.y;
    const int end        = Horizontal ? dst.Right() : dst.Bottom();
    constexpr int stride = Horizontal ? screen.width : 1;
    const int across = Horizontal ? h : w, along = Horizontal ? w : h;
    const CardContour contour(shape);
    // The sideways viewfinder is mostly one color. Write the common interior
    // in memory order, then skip only runs proven to match its exact color.
    Rect flat{};
    uint16_t flatColor = 0;
    if (Horizontal && opacity == 32) {
        flat = shape.slice(start).Intersect(shape.slice(end));
        flat.x += 2 * cardRadius;
        flat.width -= 4 * cardRadius;
        flat.y += inset + 2;
        flat.height -= 2 * (inset + 2);
        flatColor = source[h / 3 * w + w / 2];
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
        const auto* line      = source + (Horizontal ? base : base * w);
        auto* out             = pixels + (Horizontal ? i : i * screen.width);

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
            const auto* p = line + (coord >> 16) * (Horizontal ? w : 1);
            const auto c  = p[0];
            if (c == p[1] && c == p[w] && c == p[w + 1]) return c;
            const unsigned fraction = (coord >> 11) & 31;
            const unsigned x        = Horizontal ? weight : fraction;
            const unsigned y        = Horizontal ? fraction : weight;
            return mix(mix(c, p[1], x), mix(p[w], p[w + 1], x), y);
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
        rim(first, lo);
        const Run* runs = shape.output->runs.get();
        if (runs) runs += (base / tile) * ((across + tile - 1) / tile);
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
        rim(hi, last);
    }
}
}  // namespace

bool Popup::drawWarped(Canvas& canvas, uint32_t id, const Snapshot::Paint& content, CardWarp shape) const
{
    const bool skeleton = _state == Closing || openingSkeleton();
    const Rect target   = _style.target;
    const bool rebuild  = !_previews[skeleton ? 1 : 0].ready() || skeleton != _layer.skeleton;
    const auto* source =
        skeleton ? _previews[1].freeze(canvas, target, _style.fill,
                                       [&](Canvas& body, Rect box) { return drawSkeleton(body, id, box, false, 255); })
                 : _previews[0].freeze(canvas, target, _style.fill, content);
    if (!source) return false;
    if (rebuild) {
        _layer.runs     = classify(source, target, shape.horizontal);
        _layer.skeleton = skeleton;
    }
    const int alpha = (opacity() * 32 + 127) / 255;
    if (shape.horizontal)
        paint<true>(shape, _layer.pixels, source, _style, alpha);
    else
        paint<false>(shape, _layer.pixels, source, _style, alpha);
    const auto box = shape.extent();
    const auto view =
        SurfaceView::FromRgb565(_layer.pixels + box.y * screen.width + box.x, box.width, box.height, screen.width);
    return canvas.BlitSurface(id, view, {box.x, box.y}, ++_layer.version);
}
}  // namespace tab5
