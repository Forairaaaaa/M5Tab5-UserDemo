#include "view.h"
#include <assets/images.h>
#include <ui/widgets/text.h>
#include <ui/widgets/theme.h>

namespace ui {
using namespace mcui::render;

HomeView::HomeView()
{
    // Button rectangles and label anchors are independent of the artwork extents.
    hits_.Register({Brighter, {1105, 494, 81, 85}});
    hits_.Register({Dimmer, {1199, 494, 81, 85}});
    hits_.Register({Louder, {1105, 632, 81, 85}});
    hits_.Register({Quieter, {1199, 632, 81, 85}});
    constexpr int newer = TAB5_BOARD_TAB5X;
    hits_.Register({Charge, centered(285, -73 + newer, 130, 75)});
    hits_.Register({QuickCharge, centered(285, -181 + 2 * newer, 130, 75)});
    hits_.Register({External5V, centered(-107, 64 + newer, 130, 75)});
    hits_.Register({Usb5V, centered(-202, -27 + 2 * newer, 130, 75)});
    hits_.Register({Antenna, centered(-383, -191 + newer, 130, 75)});
    hits_.Register({Wifi, wifi_style.source});
#if TAB5_BOARD_TAB5X
    hits_.Register({Port1, centered(-495, 150, 100, 60)});
#endif
    hits_.Register({Rtc, centered(422, -228, 103, 95)});
    hits_.Register({Off, centered(562, -319, 146, 70)});
    hits_.Register({Touch, centered(562, -245, 146, 70)});
    hits_.Register({Shake, centered(562, -172, 146, 70)});
    hits_.Register({Alarm, centered(562, -98, 146, 70)});
    hits_.Register({Sd, centered(-46, 300, 100, 100)});
    hits_.Register({I2c, centered(newer ? -598 : -505, newer ? 180 : 229, 100, 100)});
    hits_.Register({Gpio, centered(413, -115, 100, 100)});
    hits_.Register({Serial, centered(497, 5, 100, 100)});
    hits_.Register({Mic, centered(-154, -311, 103, 95)});
    hits_.Register({Headphone, centered(-310, 301, 100, 100)});
    hits_.Register({Music, centered(225, 279, 100, 100)});
    hits_.Register({Camera, centered(598, 10, 83, 97)});
}

HomeView::Control HomeView::hit(Point point) const
{
    return static_cast<Control>(hits_.HitTest(point));
}

static bool drawWifi(Canvas& c, const Popup& wifi, bool external_antenna)
{
    if (!wifi.draw(c, 100)) return false;
    if (wifi.state() == Popup::Closed || wifi.state() == Popup::Closing) return true;
    const auto box = wifi.bounds();
    if (!c.PushClip({int16_t(box.x + 1), int16_t(box.y + 1), int16_t(box.width - 2), int16_t(box.height - 2)}))
        return false;
    const int x      = box.x + box.width / 2;
    const int y      = box.y + box.height / 2;
    const auto field = Color::FromHex(0x725151);
    bool ok          = label(c, 102, box.x + 33, y - 80, "Connect to:", Montserrat24, 0xffffff, Align::Left);
    ok &= label(c, 103, box.x + 33, y, "And open url:", Montserrat24, 0xffffff, Align::Left);
    ok &= c.RoundRect(104, {int16_t(x - 103), int16_t(y - 105), 379, 51}, 22, field);
    ok &= c.RoundRect(105, {int16_t(x - 64), int16_t(y - 25), 336, 51}, 22, field);
    ok &= c.RoundRect(106, {int16_t(x - 274), int16_t(y + 58), 547, 77}, 22, Color::FromHex(0x5a4141));
    ok &= label(c, 107, x + 87, y - 80, TAB5_BOARD_WIFI_AP_SSID, Montserrat24, 0xffffff);
    ok &= label(c, 108, x + 105, y, "http://192.168.4.1", Montserrat24, 0xffffff);
    if (external_antenna) {
        ok &= label(c, 109, x, y + 83, "Using external antenna", theme::body, 0xffffff);
        ok &= label(c, 110, x, y + 109, "please make sure it's connected.", theme::body, 0xffffff);
    } else {
        ok &= label(c, 109, x, y + 96, "Using internal antenna.", theme::body, 0xffffff);
    }
    c.PopClip();
    return ok;
}

bool HomeView::draw(Canvas& c, const HomeState& state) const
{
    constexpr bool newer = TAB5_BOARD_TAB5X;
    const int diameter   = state.diameter;
    const Rect dot{int16_t(1011 + state.dot_x - diameter / 2), int16_t(558 + newer + state.dot_y - diameter / 2),
                   int16_t(diameter), int16_t(diameter)};
    bool ok = c.BlitSurface(1, assets::launcher_bg, {});
    ok &= label(c, 2, 975, 111, state.time, theme::body, 0xd86037);
    ok &= label(c, 3, 975, 137, state.date, Montserrat18, 0xd86037);
    ok &= label(c, 4, 1235, 467 + state.brightness.offset, state.brightness.text, Montserrat36, 0xfefefe);
    ok &= label(c, 5, 1273, 434, state.panel_ic, Montserrat16, 0x55866d, Align::Right);
    ok &= label(c, 6, 1246, 607 + state.volume.offset, state.volume.text, Montserrat24, 0xfefefe);
    ok &= label(c, 7, 838, 25, state.voltage, theme::body, 0x333333, Align::Right);
    ok &= label(c, 8, 838, 57, state.current, theme::body, 0x333333, Align::Right);
    ok &= label(c, 9, 615, 442, state.temperature, Montserrat18, 0x535353);
    ok &= label(c, 10, 1019, 513 + newer, state.axes[0], Montserrat16, 0x606060, Align::Left);
    ok &= label(c, 11, 951, 578 + newer, state.axes[1], Montserrat16, 0x606060, Align::Left);
    ok &= label(c, 12, 1019, 605 + newer, state.axes[2], Montserrat16, 0x606060, Align::Left);
    ok &= c.RoundRect(13, dot, diameter / 2, Color::FromHex(0xff589d));
    if (state.charging) {
        ok &= c.BlitSurface(14, assets::chg_arrow_up, {916, 69 + newer});
        ok &= c.BlitSurface(15, assets::chg_arrow_down, {846, 86 + newer});
    }
    ok &= c.BlitSurface(16, state.charge_enabled ? assets::sw_chg_on : assets::sw_chg_off, {888, 266 + newer});
    ok &= c.BlitSurface(17, state.quick_charge ? assets::sw_qc_on : assets::sw_qc_off, {888, 158 + 2 * newer});
    ok &= c.BlitSurface(18, state.ext_5v ? assets::sw_on : assets::sw_off, {496, 403 + newer});
    ok &= c.BlitSurface(19, state.usb_5v ? assets::sw_on : assets::sw_off, {401, 312 + 2 * newer});
    ok &= c.BlitSurface(20, state.external_antenna ? assets::sw_rf_h : assets::sw_rf_l, {220, 148 + newer});
#if TAB5_BOARD_TAB5X
    ok &= c.BlitSurface(21, state.ext_port1 ? assets::sw_s_on : assets::sw_s_off, {118, 495});
#endif
    if (state.usb_c) ok &= c.BlitSurface(22, assets::arrow_state_on, {4, newer ? 325 : 347});
    if (state.usb_a) ok &= c.BlitSurface(23, assets::arrow_state_on, {4, newer ? 173 : 172});
    if (state.headphone) ok &= c.BlitSurface(24, assets::arrow_state_on, {4, newer ? 449 : 498});
    return ok && drawWifi(c, state.wifi, state.external_antenna);
}
}  // namespace ui
