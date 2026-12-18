#include "panel_test.h"
#include <common/simulated_hal.h>
#include <views/panels/styles.h>

struct Board : PanelBoard {
    SimulatedHal simulator;
    ChipInfo info       = simulator.getChipInfo();
    SystemStatus status = simulator.getSystemStatus();
    int probes = 0, samples = 0;
    ChipInfo getChipInfo() override
    {
        ++probes;
        return info;
    }
    SystemStatus getSystemStatus() override
    {
        ++samples;
        return status;
    }
};

int main(int, char** argv)
{
    Board board;
    if (board.info.cpuMHz != (TAB5_BOARD_TAB5X ? 400 : 360) || board.info.psramMHz != (TAB5_BOARD_TAB5X ? 250 : 200) ||
        board.info.psramBytes != 32 * 1024 * 1024 || board.info.flashBytes != 16 * 1024 * 1024)
        return 1;
    Replay r(board, argv);
    board.status.uptimeSeconds = 83;
    const auto home            = r.pixels;
    r.now                      = 0xfffffd00;
    r.tap(640, 523);
    if (board.probes != 1 || board.samples != 1) return 14;
    r.advance(180);
    r.save("opening");
    const auto mint = mcui::render::Color::FromHex(0x65deb1).ToRgb565();
    if (std::count(r.pixels.begin(), r.pixels.end(), mint) < 100) return 15;
    r.advance(720);
    if (board.probes != 1 || board.samples != 1 || r.pixels == home) return 2;
    r.save("chip");
    const auto first = r.pixels;
    // The soft shadow can reach the top edge of P4. Compare the logo and memory labels below it.
    static_assert(tab5::p4Style.target.Bottom() < tab5::p4Style.source.y);
    for (int y = 490; y < 586; ++y) {
        const int start = y * 1280 + 578;
        if (!std::equal(home.begin() + start, home.begin() + start + 260, first.begin() + start)) return 12;
    }
    // The panel reuses the center of this board's P4 artwork at its native resolution.
    for (int y = 0; y < 92; ++y) {
        const auto src = home.begin() + (477 + TAB5_BOARD_TAB5X + y) * 1280 + 594;
        if (!std::equal(src, src + 92, first.begin() + (104 + y) * 1280 + 428)) return 13;
    }
    r.tap(890, 94);  // Tapping the PSRAM readout must leave the card open.
    board.status.uptimeSeconds++;
    r.advance(98);
    if (board.samples != 1 || r.pixels != first) return 3;
    r.advance(1);
    if (board.probes != 1 || board.samples != 2 || r.pixels == first) return 4;

    const auto bar             = [&] { return r.pixels[132 * 1280 + 644]; };
    const auto filled          = bar();
    const auto normal          = board.status;
    board.status.psramFree     = 0;
    board.status.internalFree  = 0;
    board.status.uptimeSeconds = UINT32_MAX;
    r.advance(1000);
    if (bar() == filled) return 5;
    r.save("exhausted");
    r.dismiss(640, 523);
    r.advance(1500);
    if (board.samples != 3 || r.pixels != home) return 6;

    board.status = normal;
    board.status.uptimeSeconds--;
    for (int y : {520, 567}) {
        r.open(810, y);
        if (r.pixels != first) return 7;
        r.dismiss(810, y);
        if (r.pixels != home) return 8;
    }
    if (board.probes != 3 || board.samples != 7) return 9;

    board.info   = {};
    board.status = {};
    r.open(640, 523);
    if (bar() == filled || r.pixels == home) return 10;
    r.save("unavailable");

    // The right-aligned HH:MM:SS must stay put as the digits and day count change.
    auto uptime = [&](int x, int width) {
        std::vector<uint16_t> pixels;
        for (int y = 367; y < 389; ++y) {
            const auto start = r.pixels.begin() + y * 1280 + x;
            pixels.insert(pixels.end(), start, start + width);
        }
        return pixels;
    };
    const auto zero = uptime(796, 100), prefix = uptime(700, 96);
    const auto firstColon = uptime(826, 5), secondColon = uptime(861, 5);
    for (unsigned seconds : {59u, 60u, 3599u, 3600u, 40271u, 86399u, 86400u, UINT32_MAX}) {
        board.status.uptimeSeconds = seconds;
        r.advance(1000);
        if (uptime(826, 5) != firstColon || uptime(861, 5) != secondColon) return 16;
        if (seconds == 86400 && (uptime(796, 100) != zero || uptime(700, 96) == prefix)) return 17;
    }
    r.dismiss();
    if (r.pixels != home) return 11;
}
