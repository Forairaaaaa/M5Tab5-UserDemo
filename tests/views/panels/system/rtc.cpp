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
    const auto idle = r.pixels;
    r.event(hal::Input::Down, 1087, 625);
    r.advance(16);
    if (r.pixels == idle || !board.writes.empty()) return 1;
    r.event(hal::Input::Cancel, 1087, 625);
    r.advance(16);
    if (r.pixels != idle) return 2;
    r.swipe(997, 447, 357);
    r.dismiss();
    if (!board.writes.empty() || progressions != 1) return 3;

    r.wall = 1769875140;  // 2026-01-31 23:59:00
    r.open(1062, 132);
    r.tap(568, 291);
    r.save("years");
    r.tap(538, 489);  // 2024
    r.tap(784, 291);
    r.save("months");
    r.tap(696, 369);  // February, clamp 31 to 29
    const auto leap = r.pixels;
    r.tap(636, 450);  // 6th
    if (r.pixels == leap) return 4;
    r.tap(756, 621);  // leap day
    r.tap(816, 621);  // blank March cell
    if (r.pixels != leap) return 5;
    r.swipe(997, 447, 395);
    r.swipe(1087, 447, 395);
    r.swipe(1177, 447, 499);
    r.save("leap");
    if (!board.writes.empty()) return 6;
    r.tap(1087, 625);
    r.event(hal::Input::Up, 1087, 625);
    r.advance(400);
    if (board.writes.size() != 1) return 7;
    auto t = board.writes.back();
    if (t.tm_year != 124 || t.tm_mon != 1 || t.tm_mday != 29 || t.tm_wday != 4 || t.tm_yday != 59 || t.tm_hour ||
        t.tm_min || t.tm_sec != 59)
        return 8;
    r.tap(568, 291);
    r.tap(643, 489);  // 2025
    r.tap(1087, 625);
    r.dismiss();
    if (board.writes.size() != 2 || board.writes.back().tm_mday != 28 || board.writes.back().tm_year != 125) return 9;

    r.open(1062, 132);
    r.tap(784, 291);
    r.tap(696, 369);  // February 2026 fits four weeks.
    const auto february = r.pixels;
    r.tap(516, 401);  // 1st
    if (r.pixels == february) return 10;
    r.tap(876, 617);  // 28th
    if (r.pixels != february) return 11;
    r.save("four");
    r.tap(784, 291);
    r.tap(696, 449);  // May 2026 spans six weeks.
    r.tap(516, 629);  // 31st
    r.save("six");
    r.tap(568, 291);
    r.tap(1087, 625);  // Dismiss the year picker without writing.
    r.tap(1087, 499);  // 59 -> 00
    r.tap(1177, 343);  // 00 -> 58
    r.event(hal::Input::Down, 997, 469);
    r.event(hal::Input::Move, 1177, 489);
    r.advance(16);
    r.save("drag");
    r.event(hal::Input::Up, 1087, 625);  // End over Apply, still changing hours.
    r.advance(16);
    if (board.writes.size() != 2) return 12;
    r.tap(1087, 625);
    if (board.writes.size() != 3) return 13;
    t = board.writes.back();
    if (t.tm_year != 126 || t.tm_mon != 4 || t.tm_mday != 31 || t.tm_hour != 20 || t.tm_min || t.tm_sec != 58)
        return 14;

    r.tap(568, 291);
    r.swipe(600, 350, 656);
    r.tap(537, 361);  // first year
    r.tap(1087, 625);
    if (board.writes.size() != 4 || board.writes.back().tm_year != 100) return 15;
    r.tap(568, 291);
    for (int i = 0; i < 5; ++i) r.swipe(600, 636, 340);
    r.tap(843, 617);  // last year
    r.tap(1087, 625);
    if (board.writes.size() != 5 || board.writes.back().tm_year != 199) return 16;
    r.tap(568, 291);
    r.save("last");
}
