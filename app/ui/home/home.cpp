#include "home.h"
#include <ui/widgets/text.h>
#include <ui/widgets/theme.h>
#include <audio/tones.h>
#include <ui/widgets/format.h>
#include <assets/images.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace ui {
using namespace mcui::render;

Home::Home(hal::HalBase& devices) : devices_(devices)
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
    hits_.Register({Wifi, centered(-309, -187, 60, 60)});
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
    brightness_.text = std::to_string(devices_.getDisplayBrightness());
    volume_.text     = std::to_string(devices_.getSpeakerVolume());
    panel_ic_        = "LCD IC: " + devices_.getDisplayPanelIc();
    readSwitches(0);
}

bool Home::input(const hal::Input& event)
{
    const auto hit = static_cast<Control>(hits_.HitTest({event.x, event.y}));
    if (notices_.intercept(event) || wifi_.intercept(event, hit == Antenna)) {
        down_ = None;
        return true;
    }
    if (panel_) {
        panel_->input(event);
        down_ = None;
        return true;
    }
    if (wifi_.state() != Popup::Closed && hit != Antenna) {
        down_ = None;
        return false;
    }
    switch (event.kind) {
        case hal::Input::Down:
            down_ = hit;
            break;
        case hal::Input::Move:
            if (hit != down_) down_ = None;
            break;
        case hal::Input::Up:
            if (std::exchange(down_, None) == hit && hit != None) {
                if (hit == Rtc)
                    panel_ = rtcPanel(devices_, notices_, event.time_ms);
                else if (hit >= Off && hit <= Alarm)
                    panel_ = powerPanel(devices_, notices_, event.time_ms, static_cast<PowerAction>(hit - Off));
                else if (hit == Sd)
                    panel_ = sdPanel(devices_, notices_, event.time_ms);
                else if (hit == I2c)
                    panel_ = i2cPanel(devices_, notices_, event.time_ms);
                else if (hit == Gpio)
                    panel_ = gpioPanel(devices_, notices_, event.time_ms);
                else if (hit == Serial)
                    panel_ = serialPanel(devices_, notices_, event.time_ms);
                else if (hit == Mic || hit == Headphone)
                    panel_ = micPanel(devices_, notices_, event.time_ms, hit == Headphone);
                else if (hit == Music)
                    panel_ = musicPanel(devices_, notices_, event.time_ms);
                else if (hit == Camera)
                    panel_ = cameraPanel(devices_, notices_, event.time_ms);
                else if (hit >= Charge)
                    toggle(hit, event.time_ms);
                else
                    adjust(hit, event.time_ms);
                return true;
            }
            break;
        case hal::Input::Cancel:
            down_ = None;
            break;
        default:
            break;
    }
    return false;
}

void Home::Readout::feedback(uint32_t now, bool up)
{
    changed = now;
    offset = kick = up ? -8 : 8;
}

bool Home::Readout::step(uint32_t now)
{
    if (!offset) return false;
    const auto elapsed = std::min<uint32_t>(200, now - changed);
    const int next     = kick * (200 - int(elapsed)) / 200;
    return std::exchange(offset, next) != next;
}

void Home::adjust(Control control, uint32_t now)
{
    const bool light = control == Brighter || control == Dimmer;
    const bool up    = control == Brighter || control == Louder;
    auto& label      = light ? brightness_ : volume_;
    label.feedback(now, up);
    const int before = light ? devices_.getDisplayBrightness() : devices_.getSpeakerVolume();
    const int target = std::clamp(before + (up ? 20 : -20), light ? 20 : 0, 100);
    if (target == before) {
        if (up || light) audio::play_tone_from_midi(up ? 96 : 76);
    } else if (light) {
        audio::play_tone_from_midi(up ? 88 : 84);
        devices_.setDisplayBrightness(target);
    } else {
        // Leave the falling tone audible when going from 20 to mute.
        if (!up) audio::play_tone_from_midi(84);
        devices_.setSpeakerVolume(target);
        if (up) audio::play_tone_from_midi(88);
    }
    label.text = std::to_string(light ? devices_.getDisplayBrightness() : devices_.getSpeakerVolume());
}

void Home::Motion::target(int position, uint32_t now)
{
    if (to == position) return;
    from  = value;
    to    = position;
    start = now;
}

bool Home::Motion::step(uint32_t now)
{
    const float progress = std::min(1.f, float(now - start) / duration);
    const int next       = std::lround(from + (to - from) * progress);
    return std::exchange(value, next) != next;
}

bool Home::update(uint32_t now, std::time_t wall_time)
{
    bool changed = wifi_.update(now);
    if (panel_) {
        changed |= panel_->update(now, wall_time);
        if (panel_->finished()) panel_.reset();
    }
    changed |= notices_.update(now);
    changed |= brightness_.step(now);
    changed |= volume_.step(now);
    changed |= x_.step(now);
    changed |= y_.step(now);
    changed |= size_.step(now);

    if (initial_ || now - sensors_at_ >= 100) {
        devices_.updatePowerMonitorData();
        const auto& power = devices_.powerMonitorData;
        voltage_          = format_power(power.busVoltage, 'V');
        current_          = format_power(power.shuntCurrent, 'A');
        charging_         = power.shuntCurrent >= 0;
        devices_.updateImuData();
        const auto& imu = devices_.imuData;
        axes_           = {format_axis('X', imu.accelX), format_axis('Y', imu.accelY), format_axis('Z', imu.accelZ)};
        x_.target(std::clamp(int(imu.accelX * 50), -50, 50), now);
        y_.target(std::clamp(int(imu.accelY * 50), -50, 50), now);
        const auto motion = std::max({std::abs(imu.accelX), std::abs(imu.accelY), std::abs(imu.accelZ),
                                      std::abs(imu.gyroX), std::abs(imu.gyroY), std::abs(imu.gyroZ)});
        size_.target(22 + int(36 * std::clamp(motion - 1.f, 0.f, 1.f)), now);
        sensors_at_ = now;
        changed     = true;
    }
    if (initial_ || now - clock_at_ >= 1000) {
        if (const auto* local = std::localtime(&wall_time)) {
            time_ = format_time(*local);
            date_ = format_date(*local);
        }
        temperature_ = std::to_string(devices_.getCpuTemp());
        clock_at_    = now;
        changed      = true;
    }
    if (initial_ || now - switches_at_ >= 200) {
        if (!initial_) readSwitches(now);
        switches_at_ = now;
        changed      = true;
    }
    initial_ = false;
    return changed;
}

bool Home::draw(Canvas& c) const
{
    constexpr bool newer = TAB5_BOARD_TAB5X;
    const int diameter   = size_.value;
    const Rect dot{int16_t(1011 + x_.value - diameter / 2), int16_t(558 + newer + y_.value - diameter / 2),
                   int16_t(diameter), int16_t(diameter)};
    bool ok = c.BlitSurface(1, assets::launcher_bg, {});
    ok &= label(c, 2, 975, 111, time_, theme::body, 0xd86037);
    ok &= label(c, 3, 975, 137, date_, Montserrat18, 0xd86037);
    ok &= label(c, 4, 1235, 467 + brightness_.offset, brightness_.text, Montserrat36, 0xfefefe);
    ok &= label(c, 5, 1273, 434, panel_ic_, Montserrat16, 0x55866d, Align::Right);
    ok &= label(c, 6, 1246, 607 + volume_.offset, volume_.text, Montserrat24, 0xfefefe);
    ok &= label(c, 7, 838, 25, voltage_, theme::body, 0x333333, Align::Right);
    ok &= label(c, 8, 838, 57, current_, theme::body, 0x333333, Align::Right);
    ok &= label(c, 9, 615, 442, temperature_, Montserrat18, 0x535353);
    ok &= label(c, 10, 1019, 513 + newer, axes_[0], Montserrat16, 0x606060, Align::Left);
    ok &= label(c, 11, 951, 578 + newer, axes_[1], Montserrat16, 0x606060, Align::Left);
    ok &= label(c, 12, 1019, 605 + newer, axes_[2], Montserrat16, 0x606060, Align::Left);
    ok &= c.RoundRect(13, dot, diameter / 2, Color::FromHex(0xff589d));
    if (charging_) {
        ok &= c.BlitSurface(14, assets::chg_arrow_up, {916, 69 + newer});
        ok &= c.BlitSurface(15, assets::chg_arrow_down, {846, 86 + newer});
    }
    ok &= c.BlitSurface(16, charge_enabled_ ? assets::sw_chg_on : assets::sw_chg_off, {888, 266 + newer});
    ok &= c.BlitSurface(17, quick_charge_ ? assets::sw_qc_on : assets::sw_qc_off, {888, 158 + 2 * newer});
    ok &= c.BlitSurface(18, ext_5v_ ? assets::sw_on : assets::sw_off, {496, 403 + newer});
    ok &= c.BlitSurface(19, usb_5v_ ? assets::sw_on : assets::sw_off, {401, 312 + 2 * newer});
    ok &= c.BlitSurface(20, external_antenna_ ? assets::sw_rf_h : assets::sw_rf_l, {220, 148 + newer});
#if TAB5_BOARD_TAB5X
    ok &= c.BlitSurface(21, ext_port1_ ? assets::sw_s_on : assets::sw_s_off, {118, 495});
#endif
    if (usb_c_) ok &= c.BlitSurface(22, assets::arrow_state_on, {4, newer ? 325 : 347});
    if (usb_a_) ok &= c.BlitSurface(23, assets::arrow_state_on, {4, newer ? 173 : 172});
    if (headphone_) ok &= c.BlitSurface(24, assets::arrow_state_on, {4, newer ? 449 : 498});
    return ok && drawWifi(c) && (!panel_ || panel_->draw(c)) && notices_.draw(c);
}
}  // namespace ui
