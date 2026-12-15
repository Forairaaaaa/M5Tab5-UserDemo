#include "panel_test.h"

struct Board : PanelBoard {
    std::string calls;
    void powerOff() override
    {
        calls += 'O';
    }
    void sleepAndTouchWakeup() override
    {
        calls += 'T';
    }
    void sleepAndShakeWakeup() override
    {
        calls += 'S';
    }
    void sleepAndRtcWakeup() override
    {
        calls += 'R';
    }
};

int main(int, char** argv)
{
    Board board;
    Replay r(board, argv);
    r.now = 0xfffff000;
    r.open(1202, 41);
    r.save("power");
    r.advance(14598);
    r.dismiss(739, 238);
    r.advance(20000);
    if (!board.calls.empty()) return 1;
    r.open(1202, 41);
    r.dismiss();
    r.advance(20000);
    if (!board.calls.empty()) return 2;
    r.open(1202, 41);
    r.advance(14598);
    if (!board.calls.empty()) return 3;
    r.advance(1);
    r.tap(970, 238);
    r.advance(20000);
    if (board.calls != "O") return 4;
    const int entry[] = {41, 115, 188, 262}, button[] = {238, 238, 275, 322};
    for (int i = 0; i < 4; i++) {
        int sounds = progressions;
        r.open(1202, entry[i]);
        r.dismiss(739, button[i]);
        if (board.calls.size() != size_t(i + 1) || progressions != sounds + (i == 3 ? 1 : 2)) return 5;
        r.open(1202, entry[i]);
        r.event(hal::Input::Down, 970, button[i]);
        r.advance(50);
        if (board.calls.size() != size_t(i + 1)) return 6;
        r.event(hal::Input::Up, 970, button[i]);
        r.tap(970, button[i]);
        r.advance(20000);
    }
    if (board.calls != "OOTSR") return 7;
}
