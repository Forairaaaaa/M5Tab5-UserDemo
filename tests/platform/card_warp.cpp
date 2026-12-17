#include "panel_test.h"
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

int main(int, char** argv)
{
    using tab5::centered;
    const tab5::PopupStyle camera{centered(598, 0, 74, 74), centered(141, 0, 800, 480), tab5::Skeleton::Preview};
    if (!checkTiming(tab5::sdCardStyle)) return 4;
    if (!checkTiming(camera)) return 5;
    for (auto style : {tab5::rtcStyle, tab5::sdCardStyle, camera})
        if (!checkHandoff(style)) return 6;
    tab5::prepare_backdrop();
    tab5::FramePool::prepare();
    struct Entry {
        int x, y;
        const char* name;
    };
    for (auto [x, y, name] : {Entry{1062, 132, "rtc"}, Entry{594, 660, "sd"}, Entry{1238, 360, "camera"}}) {
        Board board;
        Replay view(board, argv);
        view.advance(800);
        const auto home = view.pixels;
        view.tap(x, y);
        for (int i = 0; i < 5; ++i) view.advance(18);
        view.save(std::string(name) + "-open");
        if (board.cameras || view.pixels == home) return 1;
        view.tap(24, 20);
        view.advance(75);
        view.tap(x, y);
        for (int i = 0; i < 55; ++i) view.advance(17);
        view.save(std::string(name) + "-rest");
        if (view.pixels == home || board.cameras != int(x == 1238)) return 2;
        view.tap(24, 20);
        for (int i = 0; i < 6; ++i) view.advance(17);
        view.save(std::string(name) + "-close");
        view.advance(800);
        if (view.pixels != home) return 3;
    }
}
