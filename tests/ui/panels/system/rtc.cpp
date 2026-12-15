#include "panel_test.h"

struct Board : PanelBoard {
    std::vector<tm> writes;
    void setRtcTime(tm t) override
    {
        writes.push_back(t);
    }
};

int main(int, char** argv)
{
    Board board;
    Replay r(board, argv);
    r.open(1062, 132);
    r.save("rtc");
    r.swipe(560, 629, 539);
    r.dismiss();
    if (!board.writes.empty() || progressions != 2) return 1;

    r.wall = 1769875140;  // 2026-01-31 23:59:00
    r.open(1062, 132);
    r.tap(630, 295);
    r.tap(630, 505);  // 2024
    r.tap(934, 295);
    r.tap(934, 382);   // February, clamp 31 to 29
    r.tap(750, 423);   // 6th
    r.tap(955, 528);   // leap day
    r.tap(1059, 528);  // inactive March cell
    r.swipe(564, 630, 600);
    r.swipe(744, 630, 600);
    r.swipe(924, 630, 660);
    if (!board.writes.empty()) return 2;
    r.tap(1134, 630);
    r.event(hal::Input::Up, 1134, 630);
    r.advance(400);
    if (board.writes.size() != 1) return 3;
    auto t = board.writes.back();
    if (t.tm_year != 124 || t.tm_mon != 1 || t.tm_mday != 29 || t.tm_wday != 4 || t.tm_yday != 59 || t.tm_hour ||
        t.tm_min || t.tm_sec != 59)
        return 4;
    r.tap(630, 295);
    r.tap(630, 382);  // 2025
    r.tap(1134, 630);
    r.dismiss();
    if (board.writes.size() != 2 || board.writes.back().tm_mday != 28 || board.writes.back().tm_year != 125) return 5;
}
