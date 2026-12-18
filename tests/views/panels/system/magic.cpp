#include "panel_test.h"
#include <views/magic/game.h>
#include <views/magic/stage.h>

using namespace tab5::magic;
using hal::Input;

struct Board final : PanelBoard {
    int position = 0, starts = 0, stops = 0;
    bool paused = false;
    bool startMagicMusic() override
    {
        position = 0;
        paused   = false;
        ++starts;
        return true;
    }
    int magicMusicMs() override
    {
        return position;
    }
    void pauseMagicMusic(bool pause) override
    {
        paused = pause;
    }
    void stopMagicMusic() override
    {
        ++stops;
    }
};

bool charts()
{
    size_t total = 0;
    for (int level = 0; level < 3; ++level) {
        auto notes = chart(level);
        if (notes.size() <= total || notes.front().start != 4 * beat + attackOffset) return false;
        total = notes.size();
        int end[2]{}, holds = 0, pairs = 0;
        for (auto n : notes) {
            const int hand = n.x > 640;
            if (n.start - end[hand] < 300 || n.end < n.start || n.end >= duration) return false;
            end[hand] = n.end;
            holds += n.end > n.start;
            pairs += n.chord;
        }
        if (!holds || (level > 0) != bool(pairs)) return false;
        // A chord may arrive right hand first, with either contact ID.
        Game game(level);
        for (int t = attackOffset; t < duration; t += beat / 4) {
            for (auto it = notes.rbegin(); it != notes.rend(); ++it) {
                auto n       = *it;
                const int id = n.x < 640;
                if (n.start == t) game.down(t, n.x, id);
                if (n.end == t) game.up(t, id);
            }
            game.advance(t);
        }
        if (game.score() != 1000000 || game.counts[Perfect] != int(total)) return false;
        std::printf("%zu notes, %d holds, %d pairs\n", total, holds, pairs / 2);
        Game idle(level);
        idle.advance(duration);
        if (idle.counts[Miss] != int(total) || idle.score()) return false;
    }
    Game game(0);
    auto notes = chart(0);
    game.down(notes[0].start, notes[0].x + 150, 0);
    if (game.score() || game.combo || game.flashes[0].grade || game.flashes[0].x != notes[0].x + 150) return false;
    game.down(notes[0].start + perfectWindow, notes[0].x, 0);
    game.down(notes[1].start - goodWindow, notes[1].x, 0);
    game.advance(notes[2].start + goodWindow + 1);
    if (game.best != 2 || game.combo || game.counts != std::array{1, 1, 1}) return false;

    if (game.notes()[0].grade != Perfect || game.notes()[1].grade != Good || game.notes()[2].grade != Miss)
        return false;

    // First bass hold is paired. Releasing the melody must leave the bass active.
    notes           = chart(1);
    const auto hold = std::find_if(notes.begin(), notes.end(), [](Note n) { return n.start != n.end; });
    if (hold == notes.end() || !hold->chord) return false;
    for (int early : {80, 81}) {
        Game test(1);
        test.down(hold->start, hold->x, 1);
        test.down(hold->start, hold[1].x, 0);
        test.up(hold->start + 40, 0);
        if (test.counts[Perfect] != 1 || test.remaining().front().state != Game::LiveNote::Held) return false;
        test.up(hold->end - early, 1);
        test.advance(hold->end);
        if (test.counts[Perfect] != 1 + (early == 80)) return false;
    }
    return true;
}

bool stageDamage(Replay& r)
{
    Stage stage;
    auto frame = [&] {
        auto draw = [&](auto& c) {
            return c.FillRect(1, tab5::screen, mcui::render::Color::FromHex(0)) && stage.submit(c);
        };
        r.renderer->invalidate();
        return r.renderer->frame(draw) && r.strips->frame(draw) && r.partial == r.pixels;
    };
    auto pixel = [&](int x) { return r.pixels[88 * tab5::screen.width + x]; };

    // Reuse the same tile after an empty frame. A span joining two marks
    // at opposite edges must not bring the old centre pixel back.
    stage.begin(0, 0, 0, 0);
    stage.bar(360, 88, 8, 4, 0xffffff);
    if (!frame() || !pixel(360)) return false;
    stage.begin(0, 0, 0, 0);
    if (!frame() || pixel(360)) return false;
    stage.begin(0, 0, 0, 0);
    for (int x : {328, 392}) stage.bar(x, 88, 8, 4, 0xffffff);
    if (!frame() || !pixel(328) || pixel(360) || !pixel(392)) return false;

    // Once the span shrinks, a colour change only touches one LCD block.
    stage.begin(0, 0, 0, 0);
    stage.bar(392, 88, 8, 4, 0xffffff);
    if (!frame() || pixel(328) || !pixel(392)) return false;
    stage.begin(0, 0, 0, 0);
    stage.bar(392, 88, 8, 4, 0xff0000);
    return frame() && pixel(392) == 0xf800 && r.strips->stats().dirty_pixels == 16 * 16;
}

int main(int, char** argv)
{
    if (!charts()) return 1;
    Board b;
    Replay r(b, argv);
    r.open(640, 523);
    const auto panel = r.pixels;
    auto taps        = [&](int n) {
        for (int i = 0; i < n; ++i) r.tap(520, 368);
    };
    r.event(Input::Down, 520, 368);
    r.advance(30);
    if (random_tones != 1 || r.pixels == panel) return 2;
    r.save("press");
    r.event(Input::Up, 520, 368);
    r.advance(1);
    if (r.pixels != panel) return 3;
    taps(8);
    r.advance(901);
    taps(3);
    r.event(Input::Down, 520, 368);
    r.event(Input::Cancel, 520, 368);
    taps(7);
    r.tap(600, 251);
    taps(6);
    r.event(Input::Down, 520, 368);
    r.event(Input::Move, 530, 368);
    r.event(Input::Up, 520, 368);
    taps(9);
    r.advance(60);
    if (b.starts || r.pixels != panel) return 4;
    taps(1);
    const auto menu = r.pixels;
    if (b.starts || menu == panel || menu[0] != 0) return 5;
    r.save("select");
    // The back tip and left pause bar share an interior pixel in both states.
    constexpr int icon = 54 * 1280 + 49;
    r.event(Input::Down, 58, 58);
    r.advance(1);
    r.save("back-down");
    const auto pressed = r.pixels[icon];
    if (menu[icon] != 0xffff || !pressed || pressed == menu[icon]) return 21;
    r.event(Input::Cancel, 58, 58);
    r.advance(1);
    if (r.pixels != menu) return 22;
    for (int level = 0; level < 3; ++level) {
        r.tap(980 - 44 * level, 234 + 126 * level);
        if (b.starts != level + 1) return 7;
        // Both edges of the screen should show an empty tap immediately,
        // including a second finger, and leave the line clean afterwards.
        b.position = 1300;
        r.advance(1);
        const auto blank = r.pixels;
        for (auto kind : {Input::Down, Input::Up}) {
            r.home.input({kind, r.now, 1, 430, 0});
            r.home.input({kind, r.now, 1278, 430, 1});
        }
        r.advance(0);
        r.save("empty");
        for (int x : {1, 1278})
            if (r.pixels[538 * 1280 + x] == blank[538 * 1280 + x]) return 6;
        b.position += 160;
        r.advance(160);
        for (int x : {1, 1278})
            if (r.pixels[538 * 1280 + x] != blank[538 * 1280 + x]) return 15;
        for (int t : {1850, 2300}) {
            b.position = t;
            r.advance(50);
        }
        const auto first = chart(level).front();
        // A note has a single solid face, even over the judgement line.
        // Its entire width responds on the very first frame of contact.
        constexpr int line = 542;
        auto pixel         = [&](int dx, int dy) { return r.pixels[(line + dy) * 1280 + first.x + dx]; };
        b.position         = first.start - 16;
        r.advance(17);
        const auto face = pixel(0, 0);
        if (!face || face == 0xffff) return 17;
        for (int dx : {-64, 0, 64})
            for (int dy = -8; dy <= 8; ++dy)
                if (pixel(dx, dy) != face) return 17;
        b.position = first.start;
        r.tap(first.x, 560);
        r.save("impact");
        for (int dx : {-64, 0, 64})
            if (!pixel(dx, -6) || pixel(dx, -6) != pixel(0, -6)) return 18;
        b.position += 90;
        r.advance(90);
        r.save("hit");
        // Random outlines must travel outside the bar and redraw
        // identically while the music clock is stationary.
        auto stroke = [&](int x0, int x1) {
            for (int x = x0; x < x1; ++x)
                for (int dy = 12; dy < 76; ++dy)
                    if (r.pixels[(line + dy) * 1280 + x] || r.pixels[(line - dy) * 1280 + x]) return true;
            return false;
        };
        if (!stroke(first.x - 150, first.x - 45) || !stroke(first.x + 45, first.x + 150)) return 19;
        const auto hit = r.pixels;
        r.advance(1);
        if (r.pixels != hit) return 23;
        b.position += 140;
        r.advance(140);
        for (int dy = 12; dy < 110; ++dy)
            for (int dx = -160; dx < 160; ++dx)
                if (pixel(dx, dy)) return 20;
        if (level == 2) {
            // The two centre lanes strike together. Only the outer sides
            // should emit travelling lines, even with both contacts down.
            b.position = 10 * beat + attackOffset;
            r.home.input({Input::Down, r.now, 550, 500, 0});
            r.home.input({Input::Down, r.now, 730, 500, 1});
            b.position += 60;
            r.advance(60);
            r.save("close");
            if (!stroke(410, 530) || !stroke(750, 870)) return 25;
            if (stroke(634, 646)) return 26;
            r.home.input({Input::Up, r.now, 550, 500, 0});
            r.home.input({Input::Up, r.now, 730, 500, 1});

            // The tail of the first bass hold draws the ring inwards
            // before the music clock triggers the outward release.
            b.position = 14 * beat + attackOffset;
            r.event(Input::Down, first.x, 500);
            b.position += 810;
            r.advance(810);
            if (!pixel(0, 50) || pixel(0, 28)) return 27;
            b.position += 60;
            r.advance(60);
            if (pixel(0, 50) || !pixel(0, 28)) return 28;
            b.position += 120;
            r.advance(120);
            if (!stroke(first.x - 150, first.x - 45) || !stroke(first.x + 45, first.x + 150)) return 29;
            r.event(Input::Up, first.x, 500);
        }
        b.position = 10040;
        r.advance(17);
        r.save("notes" + std::to_string(level));
        b.position = 10800 + attackOffset;
        r.event(Input::Down, 370, 510);
        r.advance(17);
        r.save("hold" + std::to_string(level));
        r.event(Input::Up, 370, 510);
        if (r.pixels[icon] != menu[icon]) return 30;
        r.event(Input::Down, 58, 58);
        r.advance(1);
        r.save("pause-down");
        if (r.pixels[icon] != pressed) return 31;
        r.event(Input::Up, 58, 58);
        r.advance(1);
        r.save("pause");
        if (!b.paused || r.pixels[icon] != menu[icon]) return 8;
        r.tap(1026, 546);
        if (b.paused) return 9;
        if (level < 2) {
            r.event(Input::Cancel, 0, 0);
            if (!b.paused) return 10;
        } else {
            b.position = duration;
            r.advance(1);
            r.save("results");
            r.tap(1026, 546);
            if (b.starts != 4 || b.stops != 3) return 11;
            // Render a complete run with both hands, including near misses,
            // to check the cached summary against full-frame redraws.
            const auto notes = chart(level);
            for (size_t i = 0; i < notes.size(); ++i) {
                const auto note = notes[i];
                if ((i + 1) % 41 == 0) continue;
                b.position        = note.start - ((i + 1) % 9 == 0 && !note.chord ? 90 : 0);
                const auto finger = uint8_t(note.x > 640);
                r.home.input({Input::Down, r.now, note.x, 500, finger});
                // The music clock completes a sustained note at its tail.
                if (note.start == note.end) r.home.input({Input::Up, r.now, note.x, 500, finger});
                if (i == 31 || i == 104 || i == 191) {
                    b.position += 32;
                    r.advance(32);
                    r.save("play" + std::to_string(i + 1));
                }
            }
            // After the last strike fades, only the tip of the progress bar moves.
            constexpr int step = duration / tab5::screen.width;
            b.position         = duration - 3 * step;
            r.advance(1);
            if (r.pixels[tab5::screen.width - 3]) return 33;
            b.position += step;
            r.advance(step);
            if (!r.pixels[tab5::screen.width - 3] || r.strips->stats().dirty_pixels > 64 * 3) return 34;
            b.position = duration;
            r.advance(1);
            r.save("mixed");
            const auto result = r.pixels;
            r.event(Input::Down, 1026, 546);
            r.advance(1);
            r.save("replay");
            r.event(Input::Cancel, 1026, 546);
            r.advance(1);
            if (b.starts != 4 || b.stops != 4 || r.pixels != result) return 16;
        }
        r.tap(58, 58);
        if (r.pixels != menu || b.stops != b.starts) return 12;
    }
    r.tap(58, 58);
    if (r.pixels != panel) return 13;
    taps(1);
    r.advance(450);
    if (r.pixels != panel) return 14;
    return stageDamage(r) ? 0 : 32;
}
