#include <input/pointer.h>
#include <array>

using hal::Input;
int main()
{
    tab5::PointerInput source;
    Input event{};
    const auto expect = [&](Input::Kind kind, int x = 0, int y = 0) {
        return source.poll(event) && event.kind == kind && event.x == x && event.y == y;
    };
    for (auto [x, y] : std::array<std::array<int, 2>, 5>{{{0, 0}, {1279, 0}, {0, 719}, {1279, 719}, {640, 360}}}) {
        source.touch(0xffffffff, true, y, 1279 - x);
        source.touch(0, false);
        if (!expect(Input::Down, x, y) || event.timeMs != 0xffffffff || !expect(Input::Up, x, y) || event.timeMs)
            return 1;
    }
    source.mouse(1, 0, 0, false);
    source.mouse(2, 5, -7, true);
    source.mouse(3, 11, 2, true);
    source.touch(4, true, 40, 120);
    source.disconnect(5);
    source.touch(6, false);
    if (!expect(Input::Cursor, 640, 360) || !expect(Input::Cursor, 645, 353) || !expect(Input::Down, 645, 353) ||
        !expect(Input::Cursor, 656, 355) || !expect(Input::Move, 656, 355) || !expect(Input::Cancel) ||
        !expect(Input::HideCursor) || source.poll(event))
        return 2;

    source.touch(7, true, 0, 1);
    source.touch(8, true, 720, 1279);
    source.touch(9, true, 0, 2);
    source.touch(10, false);
    if (!expect(Input::Down, 1278, 0) || !expect(Input::Cancel) || source.poll(event)) return 3;
    source.touch(11, true, 141, 10);
    source.touchError(12);
    source.touch(13, false);
    if (!expect(Input::Down, 1269, 141) || !expect(Input::Cancel) || source.poll(event)) return 4;

    source.touch(14, true, 90, 40);
    source.suspend(15);
    source.touch(16, true, 90, 40);
    source.mouse(17, 900, -700, true);
    source.touch(18, false);
    if (source.wakeReady()) return 5;
    source.touch(19, true, 536, 40);
    source.touch(20, true, 537, 40);
    if (source.wakeReady()) return 6;
    source.touch(21, false);
    if (!source.wakeReady()) return 7;
    source.resume(22);
    source.mouse(23, 0, 0, false);
    if (!expect(Input::Cancel) || !expect(Input::Cursor, 1279, 0) || source.poll(event)) return 8;
    source.touch(24, true, 536, 40);
    source.touch(25, true, 536, 50);
    source.touch(26, false);
    if (!expect(Input::Down, 1239, 536) || !expect(Input::Move, 1229, 536) || !expect(Input::Up, 1229, 536)) return 9;

    source.mouse(27, 0, 0, true);
    if (!expect(Input::Down, 1279, 0)) return 10;
    for (int i = 0; i < 200; ++i) source.mouse(28 + i, -1, 1, true);
    source.mouse(228, 0, 0, false);
    if (!expect(Input::Cancel)) return 11;
    while (source.poll(event))
        if (event.kind != Input::Cursor) return 12;

    using Contact = tab5::PointerInput::Contact;
    Contact left{210, 500, true}, right{920, 410, true}, released{};
    source.contacts(300, {left, right});
    source.contacts(309, {right, left});
    source.contacts(340, {right, released});
    source.contacts(387, {left, right});
    source.contacts(414, {left, released});
    source.contacts(440, {released, released});
    if (!expect(Input::Down, 210, 500) || event.contact != 0 || !expect(Input::Down, 920, 410) || event.contact != 1 ||
        !expect(Input::Up, 210, 500) || event.contact != 0 || !expect(Input::Down, 210, 500) || event.contact != 0 ||
        !expect(Input::Up, 920, 410) || event.contact != 1 || !expect(Input::Up, 210, 500) || event.contact != 0 ||
        source.poll(event))
        return 13;
}
