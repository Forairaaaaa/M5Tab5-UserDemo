#include "panel_test.h"

using namespace mcui::render;

struct Board : PanelBoard {
    int starts = 0;
    void startCameraCapture() override
    {
        ++starts;
    }
    void gpioInitOutput(uint8_t) override
    {
        ++starts;
    }
    bool mountSdCard() override
    {
        ++starts;
        return false;
    }
};

int main(int, char** argv)
{
    struct Entry {
        int x, y;
        const char* name;
    };
    constexpr Entry panels[] = {
        {1062, 132, "rtc"},
        {1202, 41, "off"},
        {1202, 115, "touch"},
        {1202, 188, "shake"},
        {1202, 262, "alarm"},
        {594, 660, "sd"},
        {TAB5_BOARD_TAB5X ? 42 : 135, TAB5_BOARD_TAB5X ? 540 : 589, "i2c"},
        {1053, 245, "gpio"},
        {1137, 365, "rs485"},
        {486, 49, "mic"},
        {330, 661, "headphone"},
        {865, 639, "music"},
        {1238, 370, "camera"},
    };
    for (const auto& entry : panels) {
        Board board;
        Replay replay(board, argv);
        replay.tap(entry.x, entry.y);
        replay.advance(180);
        replay.save(std::string("opening-") + entry.name);
        std::vector<DrawCmd> commands(512);
        DisplayList list(commands.data(), commands.size());
        std::array<std::byte, 16384> text;
        FrameArena arena(text.data(), text.size());
        Canvas canvas(list, tab5::screen, &arena);
        if (!replay.home.draw(canvas) || board.starts) return 1;
        // Each moving window must already contain visible, clipped body commands.
        for (auto id : {200u, 205u}) {
            const auto* box = list.FindById(id);
            if (!box) {
                if (id == 200 || entry.x == 1053) return 2;
                continue;
            }
            bool visible = false;
            for (size_t i = 0; i < list.Count(); ++i) {
                const auto& cmd = list.Data()[i];
                if (cmd.id >= 210 && box->bounds.Contains(cmd.clip) && !cmd.bounds.Intersect(cmd.clip).Empty()) {
                    visible = true;
                }
            }
            if (!visible) {
                std::fprintf(stderr, "Empty panel while opening %s (%u)\n", entry.name, id);
                return 3;
            }
        }
    }
}
