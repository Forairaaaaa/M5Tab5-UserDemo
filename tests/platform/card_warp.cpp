#include "panel_test.h"
#include <display/backdrop.h>

struct Board : PanelBoard {
    int cameras = 0;
    void startCameraCapture() override
    {
        ++cameras;
    }
};

int main(int, char** argv)
{
    tab5::prepare_backdrop();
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
