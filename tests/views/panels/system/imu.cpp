#include "panel_test.h"
#include <views/panels/styles.h>
#include <widgets/ball_box.h>
#include <cmath>

using tab5::BallBox;

struct Board : PanelBoard {
    int reads = 0;
    void updateImuData() override
    {
        ++reads;
    }
};

static bool contacts(const BallBox& box)
{
    const auto& balls = box.balls();
    for (size_t i = 0; i < balls.size(); ++i) {
        const auto& a = balls[i];
        if (!(a.x >= a.radius && a.y >= a.radius && a.x <= box.width - a.radius && a.y <= box.height - a.radius))
            return false;
        for (size_t j = 0; j < i; ++j) {
            const auto& b       = balls[j];
            const float overlap = a.radius + b.radius - std::hypot(a.x - b.x, a.y - b.y);
            if (overlap > 1) {
                std::fprintf(stderr, "Overlapping balls %zu and %zu by %.2f pixels\n", i, j, double(overlap));
                return false;
            }
        }
    }
    return true;
}

static bool physics()
{
    BallBox box, slower;
    if (box.advance(50, .004f, .003f)) return false;
    for (int i = 0; i < 30; ++i) box.advance(10, -.15f, .1f);
    for (int i = 0; i < 6; ++i) slower.advance(50, -.15f, .1f);
    const auto& pink = box.balls()[0];
    if (pink.x <= 247 || pink.y >= 147 || pink.x != slower.balls()[0].x || pink.y != slower.balls()[0].y) return false;
    // Stress the corner piles, with changing gravity and a hidden-tab gap.
    box.advance(60000, 1, 0);
    for (int i = 0; i < 2000; ++i) {
        box.advance(16, i % 500 < 250 ? .65f : -.65f, i % 1000 < 500 ? .75f : -.75f);
        if (!contacts(box)) return false;
    }
    for (int i = 0; i < 300; ++i) box.advance(16, 0, 0);
    if (box.advance(80, 0, 0)) return false;

    // At rest the blue ball should only move after an impact from the pink one.
    BallBox flick;
    flick.grab(247, 147);
    flick.drag(395, 105);
    flick.release(false);
    bool hit = false, bounced = false;
    for (int i = 0; i < 70; ++i) {
        flick.advance(10, 0, 0);
        if (!contacts(flick)) return false;
        const auto& blue = flick.balls()[1];
        if (blue.vx > 100) hit = true;
        if (hit && blue.vx < -50) bounced = true;
    }
    return hit && bounced;
}

int main(int, char** argv)
{
    if (!physics()) return 1;
    static_assert(tab5::imuStyle.target.Bottom() < tab5::imuStyle.source.y);
    Board board;
    board.imuData.accelZ = 1;
    Replay r(board, argv);
    const auto home       = r.pixels;
    const auto pixel      = [&](int x, int y) { return r.pixels[y * 1280 + x]; };
    constexpr auto paper  = mcui::render::Color::FromHex(BallBox::paper).ToRgb565();
    const auto emptyField = [&] {
        constexpr auto box = tab5::imuStyle.target;
        for (const auto& ball : BallBox::initial) {
            if (pixel(box.x + 20 + int(ball.x), box.y + 20 + int(ball.y)) != paper) return false;
        }
        return true;
    };
    r.tap(899, 527);  // The blue IMU symbol to the left is separate from the crosshair.
    if (r.pixels != home) return 11;
    r.now = 0xfffffb00;
    r.tap(1011, 558);
    r.advance(180);
    r.save("opening");
    if (board.reads != 1 || r.pixels == home) return 2;
    r.advance(140);
    if (board.reads != 2 || !emptyField()) return 12;
    r.advance(60);
    r.save("fade");
    const auto red  = pixel(827, 254) >> 11;
    const auto blue = pixel(1021, 203) & 31;
    if (red < 15 || red > 19 || blue <= 3 || blue >= red || pixel(667, 317) != paper) return 13;
    // The growing ball is still well inside its resting outline at half opacity.
    if (pixel(884, 254) != paper) return 14;
    r.advance(60);
    if (pixel(889, 254) != paper) return 23;
    r.advance(55);
    if (pixel(894, 254) != paper || pixel(696, 177) != paper) return 25;
    r.advance(55);
    r.save("pop");
    if ((pixel(894, 254) >> 11) < 28 || pixel(896, 254) != paper) return 20;
    r.advance(70);
    if (pixel(892, 254) == paper || pixel(696, 177) == paper || board.reads != 7) return 21;
    r.advance(80);
    if (pixel(827, 254) != pixel(1011, 558 + TAB5_BOARD_TAB5X)) return 22;
    // A fractional radius should leave a partially covered edge on the way back.
    const auto edge = pixel(892, 254) >> 11;
    if (edge < 12 || edge > 24) return 26;
    r.advance(80);
    if (pixel(892, 254) != paper) return 27;
    r.advance(220);
    r.save("level");
    const auto level = r.pixels;
    if (pixel(827, 254) != pixel(1011, 558 + TAB5_BOARD_TAB5X) ||
        pixel(690, 149) != mcui::render::Color::FromHex(0x1a1a1a).ToRgb565())
        return 3;
    const auto sampled = board.reads;
    r.advance(31);
    if (board.reads != sampled || r.pixels != level) return 4;
    r.advance(1);
    if (board.reads != sampled + 1) return 10;
    board.imuData.accelX = -.32f;
    board.imuData.accelY = .22f;
    for (int i = 0; i < 44; ++i) {
        r.advance(32);
        if (i == 10) r.save("tilt");
    }
    r.save("pile");
    if (r.pixels == level) return 5;
    board.imuData    = {.accelZ = 1};
    const auto reads = board.reads;
    r.tap(1011, 558);
    if (!emptyField()) return 15;
    r.advance(801);
    if (r.pixels != home || board.reads != reads + 1) return 6;
    r.open(1011, 558);
    if (r.pixels != level) return 7;
    using hal::Input;
    r.event(Input::Down, 827, 254);
    r.event(Input::Move, 974, 212);
    r.event(Input::Up, 974, 212);
    for (int i = 0; i < 8; ++i) r.advance(16);
    if (r.pixels == level) return 8;
    r.save("flick");
    r.dismiss();
    if (r.pixels != home) return 9;

    // A dismissal during the stagger clears the balls. Reopening starts a new reveal.
    r.tap(1011, 558);
    r.advance(320);
    r.advance(60);
    if (emptyField() || r.pixels == level) return 16;
    r.tap(1011, 558);
    if (!emptyField()) return 17;
    r.advance(64);
    r.tap(1011, 558);
    r.advance(320);
    if (!emptyField()) return 18;
    r.advance(800);
    if (r.pixels != level) return 19;

    // On a tilted board the pink ball follows one continuous trajectory through
    // the stagger and spring handoff. Measure its center independently of the scale.
    r.dismiss();
    board.imuData.accelX = -.3f;
    r.tap(1011, 558);
    r.advance(320);
    BallBox reference;
    for (int i = 1; i <= 30; ++i) {
        r.advance(20);
        reference.advance(20, board.imuData.accelX, 0);
        if (i < 4) continue;
        int left = 700, right = 1050;
        while (left < right && (pixel(left, 254) >> 11) < 20) ++left;
        while (right > left && (pixel(right, 254) >> 11) < 20) --right;
        const int center = (left + right + 1) / 2;
        if (left == right || std::abs(center - (580 + std::lround(reference.balls()[0].x))) > 2) return 24;
    }
}
