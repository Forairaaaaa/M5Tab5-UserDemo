#include "presenter.h"
#include <audio/tones.h>
#include <ui/widgets/format.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace ui {
using enum HomeView::Control;

HomePresenter::HomePresenter(hal::HalBase& devices) : devices_(devices)
{
    state_.brightness.text = std::to_string(devices_.getDisplayBrightness());
    state_.volume.text     = std::to_string(devices_.getSpeakerVolume());
    state_.panel_ic        = "LCD IC: " + devices_.getDisplayPanelIc();
    readSwitches(0);
}

bool HomePresenter::input(const hal::Input& event)
{
    const auto hit = view_.hit({event.x, event.y});
    if (notices_.intercept(event) || state_.wifi.intercept(event, hit == Antenna)) {
        down_ = None;
        return true;
    }
    if (panel_) {
        panel_->input(event);
        down_ = None;
        return true;
    }
    if (state_.wifi.state() != Popup::Closed && hit != Antenna) {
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
                activate(hit, event.time_ms);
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

void HomePresenter::activate(Control control, uint32_t now)
{
    switch (control) {
        case Brighter:
        case Dimmer:
        case Louder:
        case Quieter:
            return adjust(control, now);
        case Charge:
        case QuickCharge:
        case External5V:
        case Usb5V:
        case Port1:
        case Antenna:
        case Wifi:
            return toggle(control, now);
        case Rtc:
            panel_ = rtcPanel(devices_, notices_, now);
            break;
        case Off:
            panel_ = powerPanel(devices_, notices_, now, PowerAction::Off);
            break;
        case Touch:
            panel_ = powerPanel(devices_, notices_, now, PowerAction::Touch);
            break;
        case Shake:
            panel_ = powerPanel(devices_, notices_, now, PowerAction::Shake);
            break;
        case Alarm:
            panel_ = powerPanel(devices_, notices_, now, PowerAction::Alarm);
            break;
        case Sd:
            panel_ = sdPanel(devices_, notices_, now);
            break;
        case I2c:
            panel_ = i2cPanel(devices_, notices_, now);
            break;
        case Gpio:
            panel_ = gpioPanel(devices_, notices_, now);
            break;
        case Serial:
            panel_ = serialPanel(devices_, notices_, now);
            break;
        case Headphone:
        case Mic:
            panel_ = micPanel(devices_, notices_, now, control == Headphone);
            break;
        case Music:
            panel_ = musicPanel(devices_, notices_, now);
            break;
        case Camera:
            panel_ = cameraPanel(devices_, notices_, now);
            break;
        case None:
        case ControlCount:
            break;
    }
}

void HomePresenter::Feedback::start(uint32_t now, bool up, int& offset)
{
    changed = now;
    offset = kick = up ? -8 : 8;
}

bool HomePresenter::Feedback::step(uint32_t now, int& offset) const
{
    if (!offset) return false;
    const auto elapsed = std::min<uint32_t>(200, now - changed);
    const int next     = kick * (200 - int(elapsed)) / 200;
    return std::exchange(offset, next) != next;
}

void HomePresenter::adjust(Control control, uint32_t now)
{
    const bool light = control == Brighter || control == Dimmer;
    const bool up    = control == Brighter || control == Louder;
    auto& label      = light ? state_.brightness : state_.volume;
    (light ? brightness_ : volume_).start(now, up, label.offset);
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

void HomePresenter::Motion::target(int position, uint32_t now, int current)
{
    if (to == position) return;
    from  = current;
    to    = position;
    start = now;
}

bool HomePresenter::Motion::step(uint32_t now, int& value) const
{
    const float progress = std::min(1.f, float(now - start) / duration);
    const int next       = std::lround(from + (to - from) * progress);
    return std::exchange(value, next) != next;
}

bool HomePresenter::update(uint32_t now, std::time_t wall_time)
{
    bool changed = state_.wifi.update(now);
    if (panel_) {
        changed |= panel_->update(now, wall_time);
        if (panel_->finished()) panel_.reset();
    }
    changed |= notices_.update(now);
    changed |= brightness_.step(now, state_.brightness.offset);
    changed |= volume_.step(now, state_.volume.offset);
    changed |= x_.step(now, state_.dot_x);
    changed |= y_.step(now, state_.dot_y);
    changed |= size_.step(now, state_.diameter);

    if (initial_ || now - sensors_at_ >= 100) {
        devices_.updatePowerMonitorData();
        const auto& power = devices_.powerMonitorData;
        state_.voltage    = format_power(power.busVoltage, 'V');
        state_.current    = format_power(power.shuntCurrent, 'A');
        state_.charging   = power.shuntCurrent >= 0;
        devices_.updateImuData();
        const auto& imu = devices_.imuData;
        state_.axes     = {format_axis('X', imu.accelX), format_axis('Y', imu.accelY), format_axis('Z', imu.accelZ)};
        x_.target(std::clamp(int(imu.accelX * 50), -50, 50), now, state_.dot_x);
        y_.target(std::clamp(int(imu.accelY * 50), -50, 50), now, state_.dot_y);
        const auto motion = std::max({std::abs(imu.accelX), std::abs(imu.accelY), std::abs(imu.accelZ),
                                      std::abs(imu.gyroX), std::abs(imu.gyroY), std::abs(imu.gyroZ)});
        size_.target(22 + int(36 * std::clamp(motion - 1.f, 0.f, 1.f)), now, state_.diameter);
        sensors_at_ = now;
        changed     = true;
    }
    if (initial_ || now - clock_at_ >= 1000) {
        if (const auto* local = std::localtime(&wall_time)) {
            state_.time = format_time(*local);
            state_.date = format_date(*local);
        }
        state_.temperature = std::to_string(devices_.getCpuTemp());
        clock_at_          = now;
        changed            = true;
    }
    if (initial_ || now - switches_at_ >= 200) {
        if (!initial_) readSwitches(now);
        switches_at_ = now;
        changed      = true;
    }
    initial_ = false;
    return changed;
}

bool HomePresenter::draw(mcui::render::Canvas& c) const
{
    return view_.draw(c, state_) && (!panel_ || panel_->draw(c)) && notices_.draw(c);
}
}  // namespace ui
