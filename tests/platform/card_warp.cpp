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

int main(int, char** argv)
{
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
