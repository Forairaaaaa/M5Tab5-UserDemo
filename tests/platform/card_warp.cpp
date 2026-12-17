#include "panel_test.h"
#include <display/backdrop.h>
#include <frame_pool.h>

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

int main(int, char** argv)
{
    using tab5::centered;
    if (!checkTiming({centered(-46, 300, 75, 75), centered(-40, 43, 566, 411), tab5::Skeleton::List})) return 4;
    if (!checkTiming({centered(598, 0, 74, 74), centered(141, 0, 800, 480), tab5::Skeleton::Preview})) return 5;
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
