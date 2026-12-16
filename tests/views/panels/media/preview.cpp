#include "panel_test.h"
#include <hal/camera_session.h>

using Frame = hal::CameraFrame;
static hal::CameraBuffer buffer()
{
    return {static_cast<uint16_t*>(std::malloc(Frame::bytes)), std::free};
}
struct Board : PanelBoard {
    hal::CameraSession session;
    hal::CameraFrames* frames = nullptr;
    int starts = 0, stops = 0;
    uint32_t id = 0;
    void startCameraCapture() override
    {
        ++starts;
        id     = session.start();
        frames = session.stream(id, buffer(), buffer());
        if (!frames) std::abort();
    }
    void stopCameraCapture() override
    {
        ++stops;
        session.stop();
    }
    bool isCameraCapturing() override
    {
        return session.active();
    }
    bool cameraFailed() override
    {
        return session.failed();
    }
    Frame takeCameraFrame() override
    {
        return session.take();
    }
    void finish(bool ok = true)
    {
        if (!session.finish(id, ok)) std::abort();
        frames = nullptr;
    }
    void publish(uint16_t value)
    {
        auto* p = frames->beginWrite();
        if (!p) std::abort();
        std::fill_n(p, 1280 * 720, value);
        p[0]                 = 0x1111;
        p[140 * 1280 + 260]  = 0x2222;
        p[579 * 1280 + 1019] = 0x3333;
        p[720 * 1280 - 1]    = 0x4444;
        if (!frames->publish()) std::abort();
    }
};

int main(int, char** argv)
{
    Board b;
    Replay r(b, argv);
    auto home = r.pixels;
    r.tap(1238, 370);
    r.dismiss();
    if (b.starts || b.stops || r.pixels != home) return 1;
    r.open(1238, 370);
    r.save("camera_opening");
    auto opening        = r.pixels;
    const auto at       = [&](int x, int y) { return r.pixels[y * 1280 + x]; };
    const auto surround = at(395, 360);
    auto rounded        = [&] {
        return at(401, 140) == surround && at(1160, 140) == surround && at(401, 579) == surround &&
               at(1160, 579) == surround && at(420, 140) != surround;
    };
    if (!rounded()) return 15;
    // The camera must leave the entire band above the card on the frozen backdrop.
    auto backdrop = [&] { return std::equal(opening.begin(), opening.begin() + 120 * 1280, r.pixels.begin()); };
    r.tap(50, 40);
    r.tap(1238, 370);
    r.advance(1100);
    if (b.starts != 1 || b.stops != 1 || r.pixels != opening) return 2;
    b.finish();
    r.advance(10);
    if (b.starts != 2 || b.stops != 1 || r.pixels != opening) return 3;
    b.publish(0x1234);
    r.advance(20);
    if (!rounded() || at(417, 140) != 0x1234 || at(1144, 579) != 0x1234 || !backdrop()) return 4;
    r.save("camera_preview");
    b.publish(0xabcd);
    r.advance(20);
    if (!rounded() || at(781, 360) != 0xabcd) return 16;
    r.tap(750, 395);
    // The window mask must not modify the borrowed frame, even at the crop corners.
    if (r.pixels[0] != 0x1111 || r.pixels.back() != 0x4444 || r.pixels[87654] != 0xabcd || at(260, 140) != 0x2222 ||
        at(1019, 579) != 0x3333)
        return 5;
    for (int i = 1; i <= 8; ++i) {
        b.publish(i);
        r.advance(10);
        if (r.pixels[87654] != i) return 6;
    }
    r.tap(118, 152);
    if (b.starts != 2 || !rounded() || at(781, 360) != 8 || !backdrop()) return 7;
    r.tap(1244, 545);
    if (b.stops != 2) return 8;
    b.finish();
    r.advance(1);
    r.advance(830);
    if (home != r.pixels) return 9;
    r.open(1238, 370);
    if (r.pixels != opening) return 10;
    b.publish(0xbeef);
    r.advance(30);
    r.tap(450, 229);
    b.finish(false);
    r.advance(40);
    if (r.pixels == opening || r.pixels[87654] == 0xbeef || b.stops != 3) return 11;
    r.dismiss();
    r.advance(801);
    if (b.stops != 3 || r.pixels != home) return 12;
    r.open(1238, 370);
    if (b.starts != 4 || r.pixels != opening) return 13;
    b.finish(false);
    r.advance(16);
    r.dismiss();
    r.advance(810);
    if (b.stops != 4 || r.pixels != home) return 14;
}
