#include "panel_test.h"
struct Board : PanelBoard {
    bool present = false;
    std::string calls;
    std::vector<FileEntry_t> files;
    bool mountSdCard() override
    {
        calls += 'M';
        return present;
    }
    std::vector<FileEntry_t> scanSdCard(const std::string& path) override
    {
        calls += path;
        return files;
    }
    void unmountSdCard() override
    {
        calls += 'U';
    }
};

int main(int, char** argv)
{
    Board b;
    Replay r(b, argv);
    r.open(594, 660);
    auto missing = r.pixels;
    r.dismiss();
    if (b.calls != "M") return 1;
    b.present = true;
    r.open(594, 660);
    r.save("sd_empty");
    auto empty = r.pixels;
    r.swipe(500, 530, 280);
    if (empty != r.pixels) return 8;
    r.dismiss();
    if (b.calls != "MM/U" || missing == empty) return 2;
    b.files = {{"DCIM", true},        {"Music", true},     {"Documents", true},
               {"readme.txt", false}, {"demo.wav", false}, {"image.jpg", false},
               {"data.csv", false},   {"log.txt", false},  {"video.mp4", false}};
    r.open(594, 660);
    r.save("sd");
    auto first = r.pixels;
    r.swipe(500, 530, 280);
    if (first == r.pixels) return 3;
    r.dismiss();
    b.files.resize(65, {"test", false});
    b.files.back() = {std::string(245, 'W') + "last.txt", false};
    r.open(594, 660);
    const auto top = r.pixels;
    r.swipe(640, 265, 570);
    if (r.pixels == top) return 9;
    r.advance(500);
    if (r.pixels != top) return 10;

    // The first vertical motion locks the axis, even if the finger then drifts sideways.
    r.event(hal::Input::Down, 640, 530);
    r.advance(20);
    r.event(hal::Input::Move, 636, 510);
    r.advance(20);
    r.event(hal::Input::Move, 535, 490);
    r.advance(120);
    r.event(hal::Input::Up, 535, 490);
    r.advance(0);
    const auto held = r.pixels;
    r.advance(100);
    if (r.pixels != held || held == top) return 11;
    r.swipe(640, 490, 530);
    if (r.pixels != top) return 12;
    r.event(hal::Input::Down, 640, 530);
    r.advance(20);
    r.event(hal::Input::Move, 640, 490);
    r.event(hal::Input::Cancel, 0, 0);
    r.advance(80);
    if (r.pixels != held) return 13;

    auto scroll_to_end = [&] {
        for (int i = 0; i < 12; ++i) r.swipe(640, 570, 265);
        r.advance(500);
    };
    auto show_suffix = [&] {
        for (int i = 0; i < 15; ++i) {
            r.event(hal::Input::Down, 830, 540);
            r.event(hal::Input::Up, 350, 560);
            r.advance(10);
        }
        r.advance(500);
    };
    scroll_to_end();
    auto end = r.pixels;
    r.swipe(640, 570, 265);
    r.advance(500);
    if (r.pixels != end) return 4;
    show_suffix();
    auto suffix = r.pixels;
    if (suffix == end) return 5;
    r.dismiss();
    b.files.back().name.back() = 'W';
    r.open(594, 660);
    scroll_to_end();
    if (r.pixels != end) return 14;
    show_suffix();
    if (suffix == r.pixels) return 6;
    r.dismiss();
    b.files.clear();
    r.open(594, 660);
    if (r.pixels != empty || b.calls != "MM/UM/UM/UM/UM/U") return 7;
}
