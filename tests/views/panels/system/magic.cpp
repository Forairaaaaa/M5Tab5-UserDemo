#include "panel_test.h"
#include <views/magic/game.h>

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
    game.down(notes[0].start + perfectWindow, notes[0].x, 0);
    game.down(notes[1].start - goodWindow, notes[1].x, 0);
    game.advance(notes[2].start + goodWindow + 1);
    if (game.best != 2 || game.combo || game.counts != std::array{1, 1, 1}) return false;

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
    r.advance(84);
    r.save("reveal");
    if (r.pixels[368 * 1280 + 520] == panel[368 * 1280 + 520] || r.pixels[0] != panel[0]) return 5;
    r.tap(980, 234);
    r.advance(430);
    r.save("select");
    const auto menu = r.pixels;
    if (b.starts || menu == panel) return 6;
    for (int level = 0; level < 3; ++level) {
        r.tap(980 - 44 * level, 234 + 126 * level);
        if (b.starts != level + 1) return 7;
        for (int t : {1300, 1850, 2300}) {
            b.position = t;
            r.advance(50);
        }
        const auto first = chart(level).front();
        b.position       = first.start;
        r.tap(first.x, 560);
        b.position += 90;
        r.advance(90);
        r.save("hit");
        b.position = 10040;
        r.advance(17);
        r.save("notes" + std::to_string(level));
        b.position = 10800 + attackOffset;
        r.event(Input::Down, 370, 510);
        r.advance(17);
        r.save("hold" + std::to_string(level));
        r.event(Input::Up, 370, 510);
        r.tap(58, 58);
        r.save("pause");
        if (!b.paused) return 8;
        r.tap(965, 482);
        if (b.paused) return 9;
        if (level < 2) {
            r.event(Input::Cancel, 0, 0);
            if (!b.paused) return 10;
        } else {
            b.position = duration;
            r.advance(1);
            r.save("results");
            r.tap(965, 482);
            if (b.starts != 4 || b.stops != 3) return 11;
            r.tap(58, 58);
        }
        r.tap(58, 58);
        if (r.pixels != menu || b.stops != b.starts) return 12;
    }
    r.tap(58, 58);
    if (r.pixels != panel) return 13;
    taps(1);
    r.advance(450);
    return r.pixels == panel ? 0 : 14;
}
