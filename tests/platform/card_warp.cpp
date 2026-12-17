#include "panel_test.h"
#include "scanout_panel.h"
#include <display/backdrop.h>
#include <frame_pool.h>
#include <views/panels/styles.h>

struct Board : PanelBoard {
    int cameras = 0;
    tab5::FramePool::Buffer first{nullptr, std::free}, second{nullptr, std::free};
    void startCameraCapture() override
    {
        first  = tab5::FramePool::borrow();
        second = tab5::FramePool::borrow();
        if (!first || !second) std::abort();
        ++cameras;
    }
    // Hold the last frame until after the close to simulate a producer
    // finishing its last transfer during the animation.
    void stopCameraCapture() override
    {
        second.reset();
    }
};

static bool checkTiming(tab5::PopupStyle style)
{
    tab5::Popup card;
    auto taper = [&] {
        const auto shape = card.warp();
        return shape.farEdge.size - shape.nearEdge.size;
    };
    card.open(style, 0);
    card.update(60);
    if (taper() < 80) return false;
    card.update(120);
    if (taper() <= 0 || taper() > 15) return false;
    card.update(160);
    if (!card.warp() || taper() != 0) return false;

    // Closing from rest still has a pronounced taper. Switching targets
    // mid-flight must preserve the current shape in both directions.
    card.update(1000);
    card.close(1000);
    card.update(1100);
    const float closing = taper();
    if (closing < 80 || !card.open(style, 1100) || taper() != closing) return false;
    card.update(1180);
    const float opening = taper();
    return card.close(1180) && taper() == opening;
}

static bool checkHandoff(tab5::PopupStyle style)
{
    using hal::Input;
    using tab5::Popup;
    Popup card;
    card.open(style, 0);
    auto motion  = card.motion();
    motion.value = 980;
    card.resume(motion, 0);
    const auto x = int16_t(style.target.x + style.target.width / 2);
    const auto y = int16_t(style.target.y + style.target.height / 2);
    if (!card.warp() || !card.intercept({Input::Down, 0, x, y})) return false;

    // A press on a placeholder must never activate the control that replaces it.
    card.update(400);
    if (card.warp() || !card.intercept({Input::Up, 400, x, y})) return false;
    if (card.intercept({Input::Down, 401, x, y})) return false;

    // Both the background and the launcher can still interrupt the skeleton.
    for (auto hit : {Popup::Hit::Bounds, Popup::Hit::Trigger}) {
        card.resume(motion, 500);
        const int16_t px = hit == Popup::Hit::Trigger ? x : 10;
        const int16_t py = hit == Popup::Hit::Trigger ? y : 10;
        if (!card.intercept({Input::Down, 500, px, py}, hit) || !card.intercept({Input::Up, 501, px, py}, hit) ||
            card.state() != Popup::Closing)
            return false;
    }
    return true;
}

static bool checkTargets()
{
    using namespace tab5;
    using hal::Input;
    Popup gpio;
    gpio.open(gpioStyle, 0);
    gpio.update(160);
    const auto left = gpio.warp().extent(), right = gpio.warp(true).extent();
    if (left.Empty() || right.Empty() || left.Right() >= right.x) return false;
    auto tap = [](Popup& card, int x, int y) {
        return card.intercept({Input::Down, 160, int16_t(x), int16_t(y)}) &&
               card.intercept({Input::Up, 160, int16_t(x), int16_t(y)});
    };
    for (const auto box : {left, right}) {
        if (!tap(gpio, box.x + box.width / 2, box.y + box.height / 2) || !gpio.active()) return false;
    }
    if (!tap(gpio, (left.Right() + right.x) / 2, 360) || gpio.active()) return false;

    Popup ap;
    ap.open(HomeView::wifiStyle, 0);
    ap.update(160);
    if (ap.intercept({Input::Down, 160, 257, 170}, Popup::Hit::ExtraContent)) return false;
    const auto box = ap.warp().extent();
    return tap(ap, box.Right() - 30, box.y + 26) && !ap.active();
}

// A missing baked template would silently take the rectangular fallback.
static bool checkLayers(Replay& view, std::string_view name)
{
    using namespace mcui::render;
    StaticDisplayList<128> commands;
    auto& list = commands.List();
    std::array<std::byte, 16384> storage;
    FrameArena arena(storage.data(), storage.size());
    Canvas canvas(list, tab5::screen, &arena);
    if (!view.home.draw(canvas)) return false;
    auto warped = [&](int id) {
        const auto* cmd = list.FindById(id);
        return cmd && cmd->type == CmdType::kBlitSurface && cmd->payload.blit_surface.src.Valid();
    };
    return warped(name == "wifi" ? 100 : 200) && (name != "gpio" || warped(205));
}

static bool checkScanout(Replay& view, int x, int y)
{
    using namespace mcui::render;
    scanout_test::Panel panel;
    const auto strip = [&](int slot) {
        constexpr int width = tab5::fastWidth;
        return Surface::FromBytes(panel.staging[slot].data(), width, tab5::fastRows, width * 2, PixelFormat::kRgb565);
    };
    auto display = std::make_unique<tab5::Renderer>(panel, strip(0), strip(1));
    auto frame   = [&](bool overlay = false) {
        auto draw = [&](Canvas& canvas) {
            if (!view.home.draw(canvas)) return false;
            return !overlay || canvas.RoundRect(4000, {727, 309, 170, 81}, 20, Color::FromHex(0x4588dd, 170));
        };
        view.renderer->invalidate();
        return view.renderer->frame(draw) && display->frame(draw) && matches(panel, view.pixels);
    };
    if (!frame()) return false;
    view.tap(x, y);
    if (!frame()) return false;
    for (int i = 0; i < 36; ++i) {
        if (i == 6) view.tap(20, 20);
        if (i == 9) view.tap(x, y);
        view.advance(17);
        if (i == 3 && panel.submitted == panel.back.data()) {
            // A queued animation page still owns both buffers. Simulate
            // a late refresh and retry the same frame once it arrives.
            const auto front = panel.frame, back = panel.back;
            const auto count = panel.submissions;
            panel.scanning   = true;
            if (frame() || panel.presented() || panel.submissions != count || panel.frame != front ||
                panel.back != back)
                return false;
            panel.scanning = false;
        }
        // Draw across the card edge and then remove the overlay while
        // the shape is moving. Both paths must match a full repaint.
        if (!frame(i == 4 || i == 13)) return false;
    }
    view.advance(800);
    if (!frame()) return false;
    view.tap(20, 20);
    for (int i = 0; i < 21; ++i) {
        view.advance(17);
        if (!frame(i == 5)) return false;
    }
    view.advance(800);
    return frame();
}

int main(int, char** argv)
{
    using namespace tab5;
    if (!checkTiming(sdCardStyle)) return 4;
    if (!checkTiming(cameraStyle)) return 5;
    if (!checkTargets()) return 8;
    for (auto style : {rtcStyle, sdCardStyle, cameraStyle, HomeView::wifiStyle, i2cStyle, gpioStyle, serialStyle,
                       dualMicStyle, headphoneStyle, musicStyle, powerStyles[0], powerStyles[1], powerStyles[2],
                       powerStyles[3], p4Style, flashStyle, psramStyle, imuStyle})
        if (!checkHandoff(style)) return 6;
    tab5::prepare_backdrop();
    tab5::FramePool::prepare();
    struct Entry {
        int x, y;
        const char* name;
    };
    constexpr Entry entries[] = {
        {1062, 132, "rtc"},      {594, 660, "sd"},
        {1238, 360, "camera"},   {1053, 245, "gpio"},
        {331, 173, "wifi"},      {1202, 41, "off"},
        {1202, 115, "touch"},    {1202, 188, "shake"},
        {1202, 262, "alarm"},    {TAB5_BOARD_TAB5X ? 42 : 135, TAB5_BOARD_TAB5X ? 540 : 589, "i2c"},
        {1137, 365, "rs485"},    {486, 49, "mic"},
        {330, 661, "headphone"}, {865, 639, "music"},
        {640, 523, "p4"},        {810, 520, "flash"},
        {810, 567, "psram"},     {1011, 558, "imu"},
    };
    for (auto [x, y, name] : entries) {
        Board board;
        board.imuData.accelZ = 1;
        Replay view(board, argv);
        view.advance(800);
        const auto home = view.pixels;
        view.tap(x, y);
        for (int i = 0; i < 5; ++i) view.advance(18);
        view.save(std::string(name) + "-open");
        if (board.cameras || view.pixels == home || !checkLayers(view, name)) return 1;
        view.tap(24, 20);
        view.advance(75);
        view.tap(x, y);
        for (int i = 0; i < 55; ++i) {
            view.advance(17);
            if (i == 9) view.save(std::string(name) + "-skeleton");
            if (i == 17) view.save(std::string(name) + "-preview");
        }
        view.save(std::string(name) + "-rest");
        if (view.pixels == home || board.cameras != int(x == 1238)) return 2;
        view.tap(24, 20);
        for (int i = 0; i < 6; ++i) view.advance(17);
        view.save(std::string(name) + "-close");
        if (!checkLayers(view, name)) return 9;
        view.advance(800);
        if (view.pixels != home) return 3;
        if (!checkScanout(view, x, y)) {
            std::fprintf(stderr, "Scanout mismatch on %s at %u ms\n", name, view.now);
            return 7;
        }
    }
}
