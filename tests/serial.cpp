#include "panel_test.h"
#include <utility>

struct Board : PanelBoard {
    std::string pending;
    int reads = 0;
    std::string uartMonitorRead() override
    {
        ++reads;
        return std::exchange(pending, {});
    }
};

int main(int, char** argv)
{
    Board b;
    Replay r(b, argv);
    r.open(1137, 365);
    auto empty = r.pixels;
    r.tap(820, 535);
    r.event(hal::Input::Up, 820, 535);
    r.save("rs485");
    auto echoed = r.pixels;
    std::string tx;
    auto& q = b.uartMonitorData.txQueue;
    while (!q.empty()) {
        tx += q.front();
        q.pop();
    }
    if (tx != "Hello M5Stack!\n" || progressions != 2 || empty == echoed) return 1;
    r.dismiss();
    int reads = b.reads;
    b.pending = "<<< Hello M5Stack!\r\n";
    r.advance(500);
    if (b.reads != reads) return 2;
    r.open(1137, 365);
    if (r.pixels != echoed) return 3;
    for (int i = 0; i < 35; ++i) {
        b.pending = "Line " + std::to_string(i) + "\n";
        r.advance(60);
    }
    auto tail = r.pixels;
    r.swipe(690, 180, 485);
    if (tail == r.pixels) return 4;
    r.swipe(690, 485, 180);
    if (tail != r.pixels) return 5;
    b.pending = std::string(4096, 'A');
    r.advance(1);
    auto full = r.pixels;
    b.pending = "A";
    r.advance(1);
    if (r.pixels != full) return 6;
    b.pending = "B";
    r.advance(1);
    if (r.pixels == full) return 7;
    b.pending = std::string(5000, '\n');
    r.advance(1);
    r.dismiss();
    r.open(1137, 365);
    if (empty != r.pixels) return 8;
}
