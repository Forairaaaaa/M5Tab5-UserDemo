#include <graphics/entrance.h>
#include <graphics/renderer.h>
#include <cmath>

using namespace mcui::render;
using tab5::HomeEntrance;
using tab5::screen;

int main()
{
    StaticDisplayList<4> commands;
    auto& list = commands.List();
    Canvas canvas(list, screen);
    int captures = 0;
    auto home    = [&](Canvas& body, Rect bounds) {
        ++captures;
        return body.FillRect(1, bounds, Color::FromHex(0xff0000));
    };

    HomeEntrance entrance(true);
    if (!entrance.draw(canvas, home) || entrance.baked()) return 1;
    for (int i = 0; i < 300; ++i) entrance.prepareNext();
    if (!entrance.baked()) return 20;
    int frames = 0, previousWidth = 0;
    for (uint32_t ms = 0; ms < HomeEntrance::duration; ++ms) {
        if (!entrance.advance(ms)) continue;
        ++frames;
        list.Clear();
        if (!entrance.draw(canvas, home) || list.Count() != 1 || entrance.advance(ms)) return 2;
        const auto& cmd = list.Data()[0];
        if (cmd.type != CmdType::kBlitSurface) return 3;
        const auto& blit = cmd.payload.blit_surface;
        const auto& src  = blit.src;
        if (!src.Valid()) return 4;
        if (entrance.elapsed() < HomeEntrance::logoDuration) continue;
        if (src.width < previousWidth || (ms < 200 && src.width > screen.width / 2)) return 5;
        previousWidth = src.width;
        if (blit.transform.a > 1.f) {
            if (src.width * blit.transform.a != screen.width || src.height * blit.transform.d != screen.height)
                return 6;
            const auto* pixels = static_cast<const uint16_t*>(src.data);
            // The near edge reaches the top first. The far corner is still on white.
            if (pixels[src.width - 1] != 0xffff || pixels[(src.height / 2) * src.width + src.width / 4] != 0xf800)
                return 7;
        }
    }
    if (captures != 1 || frames <= 12 || previousWidth != screen.width) return 8;
    entrance.release();
    if (entrance.baked() || entrance.advance(440)) return 9;

    // A stalled boot can leave a partly painted strip. Only the original is eligible.
    HomeEntrance partial(true);
    list.Clear();
    if (!partial.draw(canvas, home)) return 10;
    partial.prepareNext();
    if (partial.baked() || partial.advance(200) || !partial.advance(430) || !partial.draw(canvas, home)) return 11;
    if (list.Count() != 1 || list.Data()[0].payload.blit_surface.src.width != screen.width) return 12;

    // The small wordmark and the live home should reach the same fraction of
    // their final bounds at every pose after the left edge enters the screen.
    HomeEntrance live(false);
    tab5::LogoTurn turn;
    constexpr Rect mark{504, 308, 248, 81};
    list.Clear();
    captures = 0;
    if (!live.draw(canvas, home)) return 13;
    for (uint32_t ms = 90; ms < 420; ms += 15) {
        list.Clear();
        if (!live.advance(ms) || !live.draw(canvas, home) || list.Count() != 1) return 14;
        const auto page = list.Data()[0].bounds;
        list.Clear();
        if (!turn.draw(canvas, mark, ms, home) || !list.Count()) return 15;
        const auto logo = list.Data()[0].bounds;
        const float sx = float(mark.width) / screen.width, sy = float(mark.height) / screen.height;
        if (std::abs(logo.x - mark.x - page.x * sx) > 1 || std::abs(logo.y - mark.y - page.y * sy) > 1 ||
            std::abs(logo.Right() - mark.x - page.Right() * sx) > 1 ||
            std::abs(logo.Bottom() - mark.y - page.Bottom() * sy) > 1)
            return 16;
    }
    if (captures != 2) return 17;
    return 0;
}
