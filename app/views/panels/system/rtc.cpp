#include <views/panels/panel.h>
#include <views/format.h>
#include <algorithm>
#include <chrono>

namespace tab5 {

namespace {

using namespace mcui::render;
using namespace std::chrono;

constexpr PopupStyle _rtc_style{
    .source        = centered(436, -219, 75, 75),
    .target        = centered(214, 85, 800, 480),
    .skeleton      = Skeleton::Calendar,
    .retainPreview = true,
};
constexpr Rect _apply_button{1057, 607, 155, 43};
constexpr Rect _headers[] = {{495, 270, 354, 50}, {860, 270, 353, 50}};

constexpr Rect roller(int i)
{
    return {int16_t(489 + 180 * i), 607, 150, 44};
}

constexpr Rect cell(int i)
{
    return {int16_t(495 + 103 * (i % 7)), int16_t(373 + 35 * (i / 7)), 98, 30};
}

constexpr int _row_height   = 41;
constexpr int _visible_rows = 6;

std::string padded(int value)
{
    return (value < 10 ? "0" : "") + std::to_string(value);
}

class RtcSettingWindow final : public Panel {
public:
    RtcSettingWindow(hal::HalBase& devices, Notices& notices, uint32_t now)
        : Panel(devices, notices, _rtc_style, now, "RTC Setting")
    {
    }

private:
    // The RX8130 stores a two-digit year relative to 2000.
    bool _initialized     = false;
    int _year             = 2000;
    int _month            = 1;
    int _day              = 1;
    int _time_values[3]   = {};
    int _active_menu      = -1;
    int _offset           = 0;
    int _drag_start_value = 0;

    year_month selected_month() const
    {
        return year{_year} / unsigned(_month);
    }

    int days_in_month() const
    {
        return unsigned((selected_month() / last).day());
    }

    int first_column() const
    {
        return weekday{sys_days{selected_month() / 1}}.c_encoding();
    }

    Rect menu_bounds() const
    {
        return {_headers[_active_menu].x, 321, _headers[_active_menu].width, _row_height * _visible_rows};
    }

    int option(int i) const
    {
        return _active_menu == 0 ? 2099 - i : i + 1;
    }

    void scroll(int row)
    {
        _offset = std::clamp(row, 0, (_active_menu == 0 ? 100 : 12) - _visible_rows);
    }

    bool update(uint32_t now, std::time_t wallTime) override
    {
        if (!_initialized) {
            set_time(wallTime);
            _initialized = true;
        }
        return Panel::update(now, wallTime);
    }

    void set_time(std::time_t wallTime)
    {
        if (auto* local_time = std::localtime(&wallTime)) {
            _year           = std::clamp(local_time->tm_year + 1900, 2000, 2099);
            _month          = local_time->tm_mon + 1;
            _day            = std::min(local_time->tm_mday, days_in_month());
            _time_values[0] = local_time->tm_hour;
            _time_values[1] = local_time->tm_min;
            _time_values[2] = std::min(local_time->tm_sec, 59);
        }
    }

    void onPress(const hal::Input& event) override
    {
        _drag_start_value = _offset;
        if (_active_menu < 0) {
            for (int i = 0; i < 3; ++i) {
                if (inside(roller(i), event)) {
                    _drag_start_value = _time_values[i];
                }
            }
        }
    }

    void onDrag(const hal::Input& event) override
    {
        const int delta = _press_start.y - event.y;
        if (_active_menu >= 0) {
            if (inside(menu_bounds(), _press_start)) {
                scroll(_drag_start_value + delta / _row_height);
            }
            return;
        }
        for (int i = 0; i < 3; ++i) {
            if (inside(roller(i), _press_start)) {
                const int option_count = i == 0 ? 24 : 60;
                _time_values[i] = ((_drag_start_value + delta / 30) % option_count + option_count) % option_count;
            }
        }
    }

    void onClick(const hal::Input& event) override
    {
        if (_active_menu >= 0) {
            if (inside(menu_bounds(), event)) {
                (_active_menu == 0 ? _year : _month) = option(_offset + (event.y - menu_bounds().y) / _row_height);
                _day                                 = std::min(_day, days_in_month());
            }
            _active_menu = -1;
            return;
        }
        for (int i = 0; i < 2; ++i) {
            if (inside(_headers[i], event)) {
                _active_menu = i;
                scroll((i == 0 ? 2099 - _year : _month - 1) - 2);
                return;
            }
        }
        for (int i = 0; i < days_in_month(); ++i) {
            if (inside(cell(first_column() + i), event)) {
                _day = i + 1;
            }
        }
        if (!inside(_apply_button, event) || !inside(_apply_button, _press_start)) {
            return;
        }
        const auto date = sys_days{selected_month() / unsigned(_day)};
        std::tm local_time{};
        local_time.tm_year  = _year - 1900;
        local_time.tm_mon   = _month - 1;
        local_time.tm_mday  = _day;
        local_time.tm_wday  = weekday{date}.c_encoding();
        local_time.tm_yday  = (date - sys_days{year{_year} / 1 / 1}).count();
        local_time.tm_hour  = _time_values[0];
        local_time.tm_min   = _time_values[1];
        local_time.tm_sec   = _time_values[2];
        local_time.tm_isdst = -1;
        _devices.setRtcTime(local_time);
        _notices.show("Set RTC time to " + format_date(local_time) + " " + format_time(local_time), event.timeMs);
    }

    bool onDraw(Canvas& canvas) const override
    {
        bool ok             = true;
        constexpr auto line = Color::FromHex(0x2c3031);
        constexpr auto blue = Color::FromHex(0x2196f3);
        for (int i = 0; i < 2; ++i) {
            auto bounds = _headers[i];
            ok &= canvas.RoundRect(210 + i * 4, bounds, 10, theme::control, 2, line);
            ok &= label(canvas, 211 + i * 4, bounds.x + 13, 295, i ? padded(_month) : std::to_string(_year),
                        theme::body, 0xfafafa, Align::Left);
            int x = bounds.Right() - 22;
            ok &= canvas.Line(212 + i * 4, {int16_t(x - 8), 290}, {int16_t(x), 298}, 4, theme::text);
            ok &= canvas.Line(213 + i * 4, {int16_t(x), 298}, {int16_t(x + 8), 290}, 4, theme::text);
        }
        constexpr const char* names[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
        for (int i = 0; i < 7; ++i) {
            ok &= label(canvas, 220 + i, cell(i).x + 49, 353, names[i], theme::body, 0xaaaaaa);
        }
        const auto begin = sys_days{selected_month() / 1} - days{first_column()};
        for (int i = 0; i < 42; ++i) {
            auto bounds       = cell(i);
            auto date         = year_month_day{begin + days{i}};
            int day           = unsigned(date.day());
            const bool active = unsigned(date.month()) == unsigned(_month);
            if (active) {
                ok &= canvas.RoundRect(230 + i * 2, bounds, 0, theme::panel, day == _day ? 2 : 1,
                                       day == _day ? blue : line);
            }
            ok &= label(canvas, 231 + i * 2, bounds.x + 49, bounds.y + 15, std::to_string(day), theme::body,
                        active ? 0xfafafa : 0xaaaaaa);
        }
        for (int i = 0; i < 3; ++i) {
            auto bounds = roller(i);
            ok &= canvas.RoundRect(320 + i * 3, bounds, 12, theme::panel, 2, line);
            ok &= label(canvas, 321 + i * 3, bounds.x + 75, 629, padded(_time_values[i]), Montserrat24, 0xfafafa);
            if (i < 2) {
                ok &= label(canvas, 322 + i * 3, bounds.x + 165, 627, ":", Montserrat24, 0xfafafa);
            }
        }
        ok &= canvas.RoundRect(330, _apply_button, 18, Color::FromHex(0xf26f42));
        ok &= label(canvas, 331, 1134, 629, "Apply", Montserrat24, 0xffffff);
        if (_active_menu >= 0) {
            auto bounds = menu_bounds();
            ok &= canvas.RoundRect(340, bounds, 8, theme::control, 1, line);
            for (int i = 0; i < _visible_rows; ++i) {
                int value     = option(_offset + i);
                bool selected = value == (_active_menu == 0 ? _year : _month);
                ok &= label(canvas, 341 + i, bounds.x + 13, bounds.y + 20 + i * _row_height, std::to_string(value),
                            theme::body, selected ? 0x2196f3 : 0xffffff, Align::Left);
            }
        }
        return ok;
    }
};

}  // namespace

PanelPtr rtcPanel(hal::HalBase& devices, Notices& notices, uint32_t now)
{
    return std::make_unique<RtcSettingWindow>(devices, notices, now);
}

}  // namespace tab5
