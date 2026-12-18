#include "view.h"
#include <assets/fonts/clock_22.h>
#include <assets/fonts/readout_56.h>
#include <assets/fonts/readout_88.h>
#include <graphics/renderer.h>
#include <graphics/text.h>
#include <graphics/theme.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace tab5 {
namespace {
using namespace mcui::render;
using namespace magic;

constexpr uint32_t ink   = 0x000000;
constexpr uint32_t white = 0xf9f5eb;
constexpr uint32_t muted = 0xb1b2b8;
constexpr Paper blue{0xb2e4f1, 0x6297b9};
constexpr Paper amber{0xffd89c, 0xe6936c};
constexpr Paper ivory{white, 0xcbbfb1};
constexpr Paper neutral{0xb2b5c0, 0x646679};
constexpr Paper grades[]      = {amber, blue, {0xf0868a, 0x9d485d}};
constexpr Paper tint[]        = {{0xbde1d3, 0x83b8ab}, blue, {0xf2ab9f, 0xce7978}};
constexpr const char* names[] = {"Easy", "Normal", "Hard"};
constexpr Rect corner{0, 0, 108, 108};
constexpr Rect action{880, 499, 292, 94};

constexpr Rect box(int x, int y, int w, int h)
{
    return {int16_t(x - w / 2), int16_t(y - h / 2), int16_t(w), int16_t(h)};
}

constexpr Rect choice(int i)
{
    return box(980 - i * 44, 234 + i * 126, 394, action.height);
}

bool topButton(Canvas& c, bool pause, bool pressed)
{
    const auto color = Color::FromHex(pressed ? muted : white);
    if (pause) return c.FillRect(1002, box(48, 54, 7, 29), color) && c.FillRect(1003, box(61, 54, 7, 29), color);
    return c.Line(1002, {42, 54}, {59, 37}, 5, color) && c.Line(1003, {42, 54}, {59, 71}, 5, color);
}

// Bake the two button cuts and the crease once for all menus.
template <int Width>
consteval auto cutMask(bool reverse = false)
{
    constexpr int h = action.height;
    std::array<uint8_t, Width * h> mask{};
    for (int y = 0; y < h; ++y) {
        const int edge = (2 * h - 1 - 2 * y) * Width * 255 / (2 * h);
        for (int x = 0; x < Width; ++x) {
            const int coverage  = std::clamp((x + 1) * 255 - edge, 0, 255);
            mask[y * Width + x] = reverse ? 255 - coverage : coverage;
        }
    }
    return mask;
}

bool key(Canvas& c, uint32_t id, Rect rect, Paper paper, const char* name, bool pressed)
{
    constexpr int cut = 32, crease = 82, h = action.height;
    static constexpr auto left = cutMask<cut>(), right = cutMask<cut>(true);
    static constexpr auto cornerMask = cutMask<crease>();
    const int16_t x = rect.x, y = rect.y + (pressed ? 5 : 0);
    const int16_t w = rect.width - cut;
    const auto face = Color::FromHex(pressed ? paper.fold : paper.face);
    const auto fold = Color::FromHex(paper.fold);
    return c.AlphaMask(id, {x, y}, left.data(), cut, h, cut, 8, face) &&
           c.FillRect(id + 1, {int16_t(x + cut), y, int16_t(w - cut), h}, face) &&
           c.AlphaMask(id + 2, {int16_t(x + w), y}, right.data(), cut, h, cut, 8, fold) &&
           c.AlphaMask(id + 4, {int16_t(x + w - crease), y}, cornerMask.data(), crease, h, crease, 8, fold) &&
           label(c, id + 3, x + rect.width / 2 - 22, y + h / 2, name, Montserrat28, ink);
}

// Screen-space coordinates of the judgement plane. Height and roll follow
// four-bar phrases, and settle before the faster responses.
struct Plane {
    float y, slope;
    static Plane at(int time)
    {
        constexpr Plane poses[] = {{542, 0}, {484, -.105f}, {501, .098f}, {417, -.075f}, {493, .125f}, {542, 0}};
        constexpr int phrase    = beat * 16;
        const int i             = time / phrase;
        if (!i) return poses[0];
        const float p = std::min(1.f, float(time % phrase) / (2 * beat));
        const float t = p * p * (3 - 2 * p);
        const auto a = poses[i - 1], b = poses[i];
        return {a.y + (b.y - a.y) * t, a.slope + (b.slope - a.slope) * t};
    }

    struct CrossSection {
        float x, y, scale;
    };
    CrossSection project(float x, int until) const
    {
        // A pinhole projection down the playing plane. At impact scale is
        // exactly one, so a tilted line never changes the input coordinate.
        const float scale    = 1800.f / (1800.f + until);
        const float distance = until * .555f * scale * (y - 118) / 424;
        return {640 + (x - 640) * scale + slope * distance, y - distance, scale};
    }
};

std::string scoreText(int score)
{
    auto text = std::to_string(score);
    return std::string(7 - text.size(), '0') + text;
}
}  // namespace

MagicView::MagicView(hal::HalBase& devices, bool reducedMotion) : _devices(devices), _reduced(reducedMotion)
{
    _devices.prepareMagicMusic();
}

MagicView::~MagicView()
{
    stop();
}

void MagicView::stop()
{
    if (_music) _devices.stopMagicMusic();
    _music   = false;
    _pressed = None;
}

void MagicView::play(int level, uint32_t now)
{
    _level = level;
    _game  = Game(level);
    _time  = 0;
    _start = now;
    _state = Playing;
    _music = _devices.startMagicMusic();
}

MagicView::Button MagicView::hit(const hal::Input& event) const
{
    const Rect point{event.x, event.y, 1, 1};
    if (corner.Contains(point)) return _state == Playing ? Pause : Back;
    if (_state == Select) {
        for (int i = 0; i < 3; ++i)
            if (choice(i).Contains(point)) return Button(Easy + i);
    }
    if (action.Contains(point)) {
        if (_state == Paused) return Resume;
        if (_state == Results) return Replay;
    }
    return None;
}

bool MagicView::input(const hal::Input& event)
{
    if (event.contact && !playing()) return true;
    const auto button = event.contact ? None : hit(event);
    if (!event.contact && event.kind == hal::Input::Down) _pressed = button;
    if (!event.contact && event.kind == hal::Input::Move && _pressed != button) _pressed = None;
    if (event.kind == hal::Input::Cancel) _pressed = None;

    if (_state == Playing && event.kind != hal::Input::Move) {
        // A touch may have waited in the queue while the display was flushing.
        const int age  = std::max<int32_t>(0, int32_t(_devices.millis() - event.timeMs));
        const int time = _music ? _devices.magicMusicMs() - age : 0;
        if (event.kind == hal::Input::Down && button == None) _game.down(time, event.x, event.contact);
        if (event.kind == hal::Input::Up) _game.up(time, event.contact);
        if (event.kind == hal::Input::Cancel) {
            _game.cancel(_time);
            if (_music) _devices.pauseMagicMusic(true);
            summarize(Paused);
        }
    }
    if (event.contact || event.kind != hal::Input::Up || std::exchange(_pressed, None) != button) return true;
    switch (button) {
        case Back:
            if (_state == Select) return false;
            stop();
            _state = Select;
            break;
        case Easy:
        case Normal:
        case Hard:
            play(button - Easy, event.timeMs);
            break;
        case Pause:
            _game.cancel(_time);
            if (_music) _devices.pauseMagicMusic(true);
            summarize(Paused);
            break;
        case Resume:
            if (_music) _devices.pauseMagicMusic(false);
            _start = event.timeMs;
            _state = Playing;
            break;
        case Replay:
            play(_level, event.timeMs);
            break;
        case None:
            break;
    }
    return true;
}

bool MagicView::update(uint32_t now)
{
    if (_state != Playing) return false;
    if (!_music) _music = _devices.startMagicMusic();
    const int position = _music ? _devices.magicMusicMs() : 0;
    if (position < 0 || (!position && now - _start > 10000)) {
        stop();
        _state = Select;
        return true;
    }
    if (position <= _time) return false;
    _time = position;
    _game.advance(_time);
    if (_time >= duration) {
        stop();
        summarize(Results);
    }
    return true;
}

bool MagicView::draw(Canvas& c) const
{
    if (!c.FillRect(1000, screen, Color::FromHex(ink)) ||
        !topButton(c, _state == Playing, _pressed == Back || _pressed == Pause))
        return false;
    if (_state == Select) return drawSelect(c);
    if (_state == Playing) return drawPlay(c);
    return drawSummary(c);
}

bool MagicView::drawSelect(Canvas& c) const
{
    bool ok = label(c, 1200, 146, 360, "Canon in D", Readout56, white, Align::Left);
    for (int i = 0; i < 3; ++i) ok &= key(c, 1210 + i * 10, choice(i), tint[i], names[i], _pressed == Easy + i);
    return ok;
}

void MagicView::summarize(State state)
{
    _state = state;
    // Reuse the playfield for a frozen, six-lane record of this take.
    // Only repaint the button when pressed, even on the densest chart.
    _stage.begin(0, 0, 0, 0);
    const auto notes  = _game.notes();
    const float scale = 1060.f / (duration - notes.front().start);
    for (const auto& note : notes) {
        const int lane    = (note.x - firstLane) / laneSpacing;
        const float x     = 110 + (note.start - notes.front().start) * scale;
        const float y     = 418 - lane * 22 - (lane >= 3 ? 14 : 0);
        const float width = std::max(4.f, (note.end - note.start) * scale);
        const auto paper  = note.state == Game::LiveNote::Done ? grades[note.grade] : Paper{0x494951, 0x33333a};
        _stage.stamp(Stage::Key, x + width / 2, y, width, 16, paper);
    }
}

bool MagicView::drawSummary(Canvas& c) const
{
    const bool pause = _state == Paused;
    bool ok          = _stage.submit(c);
    ok &= label(c, 1200, 106, 159, "Canon in D", Readout56, white, Align::Left);
    ok &= label(c, 1201, 110, 215, names[_level], Montserrat24, tint[_level].face, Align::Left);
    ok &= label(c, 1202, 1176, 183, scoreText(_game.score()), Readout88, white, Align::Right);
    constexpr const char* stats[] = {"Perfect", "Good", "Miss", "Max combo"};
    for (int i = 0; i < 4; ++i) {
        const int x     = 110 + 180 * i;
        const int count = i == 3 ? _game.best : _game.counts[i];
        ok &= label(c, 1210 + i * 2, x, 578, stats[i], Montserrat22, i == 3 ? muted : grades[i].face, Align::Left);
        ok &= label(c, 1211 + i * 2, x - 2, 529, std::to_string(count), Readout56, white, Align::Left);
    }
    return ok && key(c, 1230, action, ivory, pause ? "Resume" : "Replay", _pressed == Resume || _pressed == Replay);
}

bool MagicView::drawPlay(Canvas& c) const
{
    // Compensate one scanout interval only in the projection. Input and
    // scoring always use the original audio timestamp.
    const int visible = _time + 16;
    const auto plane  = Plane::at(_reduced ? 0 : std::min(duration - 1, visible));
    const int countIn = std::clamp(visible - attackOffset, 0, beat * 4);
    const int pulse   = countIn < beat * 4 ? std::max(0, 155 - countIn % beat) : 0;
    const int span    = _reduced ? 1280 : std::min(1280, 32 + countIn * 3);
    _stage.begin(plane.slope, plane.y, span, pulse);
    for (const auto& note : _game.remaining()) {
        if (note.state == Game::LiveNote::Done) continue;
        const bool held = note.state == Game::LiveNote::Held;
        const int lead  = held ? 0 : note.start - visible;
        if (lead >= 1330) break;
        const auto head = plane.project(note.x, lead);
        const int fade  = std::clamp(std::min((1330 - lead) * 2, int(head.y - 95) * 5), 0, 255);
        if (!fade) continue;
        const Paper paper = held ? grades[note.grade] : note.chord ? amber : blue;
        if (note.start != note.end) {
            const auto tail   = plane.project(note.x, std::min(1330, note.end - visible));
            const auto ribbon = held ? Paper{0xc48162, 0x844954} : Paper{0x456d88, 0x243953};
            _stage.hold(tail.x, tail.y, 134 * tail.scale, head.x, head.y, 134 * head.scale, ribbon, fade);
        }
        _stage.stamp(held ? Stage::Strike : Stage::Key, head.x, head.y, 158 * head.scale, (held ? 32 : 24) * head.scale,
                     paper, fade);
    }
    for (const auto& f : _game.flashes) {
        const int age  = _time - f.time;
        const int life = f.grade ? 205 : 145;
        if (age < 0 || age >= life) continue;
        const Paper paper   = f.grade ? grades[*f.grade] : neutral;
        const float p       = float(age) / life;
        const float closing = float(life - age) / (life - 33);
        const float open    = _reduced ? .45f : age < 33 ? .55f + age * .45f / 33 : closing * closing;
        const float width   = f.grade ? 158.f : 92.f;
        const float height  = !f.grade ? 34.f : *f.grade == Miss ? 38.f : 72.f;
        _stage.stamp(Stage::Strike, f.x, plane.y, width * (_reduced ? 1 : 1 + .4f * p), height * open, paper,
                     std::min(255, (life - age) * 4));
    }
    if (!_stage.submit(c)) return false;
    const int progress = std::max(1, screen.width * _time / duration);
    bool ok            = c.FillRect(1200, {0, 0, int16_t(progress), 3}, Color::FromHex(white));
    ok &= label(c, 1201, 1236, 54, scoreText(_game.score()), Clock22, white, Align::Right);
    if (_game.combo >= 2) {
        ok &= label(c, 1202, 640, 60, std::to_string(_game.combo), Readout56, white);
        ok &= label(c, 1203, 640, 107, "COMBO", Montserrat16, muted);
    }

    return ok;
}

}  // namespace tab5
