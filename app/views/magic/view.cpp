// Thanks to Pigeon Games for the moving judgement line reference.
// Phigros
// https://play.google.com/store/apps/details?id=com.PigeonGames.Phigros
//
// Thanks to Nomada Studio for the geometric animation reference.
// GRIS
// https://nomada.studio/gris-game/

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

constexpr uint32_t ink        = 0x000000;
constexpr uint32_t white      = 0xffffff;
constexpr uint32_t muted      = 0xa4a9b2;
constexpr uint32_t ice        = 0x63d7ff;
constexpr uint32_t gold       = 0xffdb88;
constexpr uint32_t coral      = 0xff6878;
constexpr uint32_t tint[]     = {0x69e1b1, ice, coral};
constexpr const char* names[] = {"Easy", "Normal", "Hard"};
constexpr Rect corner{0, 0, 108, 108};
constexpr uint32_t grades[] = {gold, ice, coral};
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
    if (pause) {
        return c.FillRect(1002, box(48, 54, 7, 29), color) && c.FillRect(1003, box(61, 54, 7, 29), color);
    }
    return c.Line(1002, {49, 54}, {61, 43}, 7, color) && c.Line(1003, {49, 54}, {61, 65}, 7, color);
}

// A parallel cut on both sides, with one pixel of coverage at each edge.
// Reuse the same mask at either end of the full-width face.
bool key(Canvas& c, uint32_t id, Rect rect, uint32_t accent, const char* name, bool pressed)
{
    constexpr int cut          = 32;
    static constexpr auto edge = [] {
        std::array<uint8_t, cut * 94> mask{};
        for (int y = 0; y < 94; ++y)
            for (int x = 0; x < cut; ++x)
                mask[y * cut + x] = std::clamp((x + 1) * 255 - (187 - 2 * y) * cut * 255 / 188, 0, 255);
        return mask;
    }();
    const int16_t x = rect.x;
    const int16_t y = rect.y + (pressed ? 6 : 0);
    const int16_t w = rect.width - cut;
    const int16_t h = rect.height;
    const auto face = Color::FromHex(pressed ? accent : 0x1b1e23);
    const auto src  = SurfaceView::FromAlpha8(edge.data(), cut, 94, cut);
    auto left       = Matrix2D::Translate(x, y);
    auto right      = Matrix2D::Translate(x + rect.width, y + h);
    right.a = right.d = -1;
    bool ok           = c.AlphaMaskTransform(id, src, left, Color::FromHex(accent));
    ok &= c.FillRect(id + 5, {int16_t(x + cut), y, 10, h}, Color::FromHex(accent));
    ok &= c.FillRect(id + 1, {int16_t(x + cut + 10), y, int16_t(w - cut - 10), h}, face);
    ok &= c.AlphaMaskTransform(id + 2, src, right, face);
    left.tx += 10;
    ok &= c.AlphaMaskTransform(id + 3, src, left, face);
    ok &= label(c, id + 4, x + 70, y + h / 2, name, Montserrat36, pressed ? ink : white, Align::Left);
    return ok;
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

constexpr int sixteenth = beat / 4;

float spread(float p)
{
    return 1 - (1 - p) * (1 - p);
}

void drawStrike(Stage& stage, const Flash& f, std::span<const Flash> flashes, float y, int time, bool reduced)
{
    const int age  = time - f.time;
    const int life = f.grade ? 225 : 145;
    if (age < 0 || age >= life) return;
    const uint32_t color = f.grade ? grades[*f.grade] : muted;
    const float p        = float(age) / life;
    const float r        = reduced ? 0.f : spread(p);
    if (reduced || !f.grade || f.grade == Miss) {
        const float size = f.grade ? 1.f : .6f;
        stage.bar(f.x, y, size * (154 + 86 * r), size * (3 + 18 * (1 - r)), color, int(255 * (1 - p)));
        if (!reduced && !f.grade) stage.ripple(f.x, y, size * (12 + 46 * r), p, color);
        return;
    }

    // Keep the space between two adjacent contacts clear.
    bool left = true, right = true;
    for (const auto& other : flashes) {
        if (!other.grade || other.grade == Miss || std::abs(other.time - f.time) >= sixteenth) continue;
        if (other.x == f.x - laneSpacing) left = false;
        if (other.x == f.x + laneSpacing) right = false;
    }
    if (age < sixteenth) {
        const float t           = float(age) / sixteenth;
        const float compression = spread(std::max(0.f, (t - .12f) / .88f));
        const float width       = 154 + (left && right ? 76 : 10) * spread(t);
        stage.bar(f.x, y, width, 21 - 18 * compression, color, int(255 * (1 - t * t)));
    }

    // The hit owns its random seed. Redrawing a frame, including a partial
    // LCD update, must reproduce exactly the same shapes and trajectories.
    uint32_t seed = f.variation;
    auto sample   = [&] {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 16) / 65536;
    };
    const int first = int(sample() * 3), order = sample() < .5f ? 1 : 2;
    const float scale = f.grade == Perfect ? 1.f : .78f;
    for (int i = 0; i < 3; ++i) {
        const auto shape     = Stage::Shape((first + order * i) % 3);
        const int delay      = i ? int(sample() * 26) : 0;
        const int lifetime   = i ? 145 + int(sample() * 50) : life;
        const float dx       = i ? (i == 1 ? -1 : 1) * (82 + sample() * 62) : (sample() - .5f) * 42;
        const float vertical = sample() - .5f;
        const float dy       = i ? (vertical < 0 ? -1 : 1) * (28 + sample() * 54) : vertical * 40;
        const float size     = i ? 11 + sample() * 15 : 48 + sample() * 12;
        const float angle    = sample() * 3.14f;
        const float spin     = (sample() - .5f) * (i ? 3.8f : 1.9f);
        if ((i == 1 && !left) || (i == 2 && !right) || age <= delay || age >= delay + lifetime) continue;
        const float t      = float(age - delay) / lifetime;
        const float travel = spread(t);
        const float radius =
            scale * (i ? size * spread(std::min(1.f, 4 * t)) * (1 - .65f * t * t) : 12 + (size - 12) * travel);
        if (radius < 2) continue;
        stage.outline(shape, f.x + int(dx * travel), y + dy * travel + (i ? 24 : 8) * t * (t - 1), radius,
                      angle + spin * travel, t, color);
    }
}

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
        const auto color  = note.state == Game::LiveNote::Done ? grades[note.grade] : 0x494951;
        _stage.bar(x + width / 2, y, width, 16, color);
    }
}

bool MagicView::drawSummary(Canvas& c) const
{
    const bool pause = _state == Paused;
    bool ok          = _stage.submit(c);
    ok &= label(c, 1200, 106, 159, "Canon in D", Readout56, white, Align::Left);
    ok &= label(c, 1201, 110, 215, names[_level], Montserrat24, tint[_level], Align::Left);
    ok &= label(c, 1202, 1176, 183, scoreText(_game.score()), Readout88, white, Align::Right);
    constexpr const char* stats[] = {"Perfect", "Good", "Miss", "Max combo"};
    for (int i = 0; i < 4; ++i) {
        const int x     = 110 + 180 * i;
        const int count = i == 3 ? _game.best : _game.counts[i];
        ok &= label(c, 1210 + i * 2, x, 578, stats[i], Montserrat22, i == 3 ? muted : grades[i], Align::Left);
        ok &= label(c, 1211 + i * 2, x - 2, 529, std::to_string(count), Readout56, white, Align::Left);
    }
    return ok && key(c, 1230, action, white, pause ? "Resume" : "Replay", _pressed == Resume || _pressed == Replay);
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
        const bool hold       = note.start != note.end;
        const uint32_t accent = note.chord ? gold : 0x46cafa;
        if (hold) {
            const auto tail = plane.project(note.x, std::min(1330, note.end - visible));
            _stage.hold(tail.x, tail.y, 130 * tail.scale, head.x, head.y, 130 * head.scale, held, fade);
            _stage.bar(tail.x, tail.y, 130 * tail.scale, 4 * tail.scale, held ? gold : accent, fade);
            // Draw the wave inward as the tail arrives. It reverses into
            // the release strike on the same audio timestamp as scoring.
            if (held && !_reduced && note.end - _time < sixteenth) {
                const float p = float(note.end - _time) / sixteenth;
                _stage.ripple(note.x, plane.y, 12 + 46 * spread(p), p, grades[note.grade]);
            }
        }
        _stage.bar(head.x, head.y, 154 * head.scale, 20 * head.scale, held ? gold : accent, fade);
    }
    for (const auto& f : _game.flashes) drawStrike(_stage, f, _game.flashes, plane.y, _time, _reduced);
    if (!_stage.submit(c)) return false;
    // The LCD flushes aligned strips. Keep the completed part of the bar
    // stable so a one-pixel advance only invalidates the leading segment.
    const int progress   = std::max(1, screen.width * _time / duration);
    const int16_t prefix = (progress - 1) / 64 * 64;
    bool ok              = !prefix || c.FillRect(1200, {0, 0, prefix, 3}, Color::FromHex(white));
    ok &= c.FillRect(1204, {prefix, 0, int16_t(progress - prefix), 3}, Color::FromHex(white));
    ok &= label(c, 1201, 1236, 54, scoreText(_game.score()), Clock22, white, Align::Right);
    if (_game.combo >= 2) {
        ok &= label(c, 1202, 640, 60, std::to_string(_game.combo), Readout56, white);
        ok &= label(c, 1203, 640, 107, "COMBO", Montserrat16, muted);
    }

    return ok;
}

}  // namespace tab5
