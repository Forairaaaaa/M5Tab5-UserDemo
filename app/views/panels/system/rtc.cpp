#include <views/panels/panel.h>
#include <views/format.h>
#include <algorithm>
#include <chrono>

namespace tab5 {
namespace {
using namespace mcui::render;
using namespace std::chrono;
constexpr Rect apply{1057, 607, 155, 43};
constexpr Rect headers[] = {{495, 270, 354, 50}, {860, 270, 353, 50}};
constexpr Rect roller(int i)
{
    return {int16_t(489 + 180 * i), 607, 150, 44};
}
constexpr Rect cell(int i)
{
    return {int16_t(495 + 103 * (i % 7)), int16_t(373 + 35 * (i / 7)), 98, 30};
}
constexpr int rowHeight = 41, visible = 6;
std::string padded(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}

class Rtc final : public Panel {
public:
    Rtc(hal::HalBase& devices, Notices& notices, uint32_t now)
        : Panel(devices, notices, {centered(436, -219, 75, 75), centered(214, 85, 800, 480)}, now, "RTC Setting")
    {
    }

private:
    // The RX8130 stores a two-digit year relative to 2000.
    int y_ = 2000, m_ = 1, d_ = 1, clock_[3] = {};
    int menu_ = -1, offset_ = 0, initial_ = 0;
    year_month monthShown() const
    {
        return year{y_} / unsigned(m_);
    }
    int daysInMonth() const
    {
        return unsigned((monthShown() / last).day());
    }
    int firstColumn() const
    {
        return weekday{sys_days{monthShown() / 1}}.c_encoding();
    }
    Rect menuBox() const
    {
        return {headers[menu_].x, 321, headers[menu_].width, rowHeight * visible};
    }
    int option(int i) const
    {
        return menu_ == 0 ? 2099 - i : i + 1;
    }
    void scroll(int row)
    {
        offset_ = std::clamp(row, 0, (menu_ == 0 ? 100 : 12) - visible);
    }
    void opened(uint32_t, std::time_t wall) override
    {
        if (auto* t = std::localtime(&wall)) {
            y_        = std::clamp(t->tm_year + 1900, 2000, 2099);
            m_        = t->tm_mon + 1;
            d_        = std::min(t->tm_mday, daysInMonth());
            clock_[0] = t->tm_hour;
            clock_[1] = t->tm_min;
            clock_[2] = std::min(t->tm_sec, 59);
        }
    }
    void press(const hal::Input& e) override
    {
        initial_ = offset_;
        if (menu_ < 0)
            for (int i = 0; i < 3; ++i)
                if (inside(roller(i), e)) initial_ = clock_[i];
    }
    void drag(const hal::Input& e) override
    {
        const int delta = start_.y - e.y;
        if (menu_ >= 0) {
            if (inside(menuBox(), start_)) scroll(initial_ + delta / rowHeight);
            return;
        }
        for (int i = 0; i < 3; ++i)
            if (inside(roller(i), start_)) {
                const int n = i == 0 ? 24 : 60;
                clock_[i]   = ((initial_ + delta / 30) % n + n) % n;
            }
    }
    void click(const hal::Input& e) override
    {
        if (menu_ >= 0) {
            if (inside(menuBox(), e)) {
                (menu_ == 0 ? y_ : m_) = option(offset_ + (e.y - menuBox().y) / rowHeight);
                d_                     = std::min(d_, daysInMonth());
            }
            menu_ = -1;
            return;
        }
        for (int i = 0; i < 2; ++i)
            if (inside(headers[i], e)) {
                menu_ = i;
                scroll((i == 0 ? 2099 - y_ : m_ - 1) - 2);
                return;
            }
        for (int i = 0; i < daysInMonth(); ++i)
            if (inside(cell(firstColumn() + i), e)) d_ = i + 1;
        if (!inside(apply, e) || !inside(apply, start_)) return;
        const auto date = sys_days{monthShown() / unsigned(d_)};
        std::tm t{};
        t.tm_year  = y_ - 1900;
        t.tm_mon   = m_ - 1;
        t.tm_mday  = d_;
        t.tm_wday  = weekday{date}.c_encoding();
        t.tm_yday  = (date - sys_days{year{y_} / 1 / 1}).count();
        t.tm_hour  = clock_[0];
        t.tm_min   = clock_[1];
        t.tm_sec   = clock_[2];
        t.tm_isdst = -1;
        devices_.setRtcTime(t);
        notices_.show("Set RTC time to " + format_date(t) + " " + format_time(t), e.time_ms);
    }
    bool content(Canvas& c) const override
    {
        bool ok             = true;
        constexpr auto line = Color::FromHex(0x2c3031);
        constexpr auto blue = Color::FromHex(0x2196f3);
        for (int i = 0; i < 2; ++i) {
            auto r = headers[i];
            ok &= c.RoundRect(210 + i * 4, r, 10, theme::control, 2, line);
            ok &= label(c, 211 + i * 4, r.x + 13, 295, i ? padded(m_) : std::to_string(y_), theme::body, 0xfafafa,
                        Align::Left);
            int x = r.Right() - 22;
            ok &= c.Line(212 + i * 4, {int16_t(x - 8), 290}, {int16_t(x), 298}, 4, theme::text);
            ok &= c.Line(213 + i * 4, {int16_t(x), 298}, {int16_t(x + 8), 290}, 4, theme::text);
        }
        constexpr const char* names[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
        for (int i = 0; i < 7; ++i) ok &= label(c, 220 + i, cell(i).x + 49, 353, names[i], theme::body, 0xaaaaaa);
        const auto begin = sys_days{monthShown() / 1} - days{firstColumn()};
        for (int i = 0; i < 42; ++i) {
            auto r            = cell(i);
            auto date         = year_month_day{begin + days{i}};
            int day           = unsigned(date.day());
            const bool active = unsigned(date.month()) == unsigned(m_);
            if (active) ok &= c.RoundRect(230 + i * 2, r, 0, theme::panel, day == d_ ? 2 : 1, day == d_ ? blue : line);
            ok &= label(c, 231 + i * 2, r.x + 49, r.y + 15, std::to_string(day), theme::body,
                        active ? 0xfafafa : 0xaaaaaa);
        }
        for (int i = 0; i < 3; ++i) {
            auto r = roller(i);
            ok &= c.RoundRect(320 + i * 3, r, 12, theme::panel, 2, line);
            ok &= label(c, 321 + i * 3, r.x + 75, 629, padded(clock_[i]), Montserrat24, 0xfafafa);
            if (i < 2) ok &= label(c, 322 + i * 3, r.x + 165, 627, ":", Montserrat24, 0xfafafa);
        }
        ok &= c.RoundRect(330, apply, 18, Color::FromHex(0xf26f42));
        ok &= label(c, 331, 1134, 629, "Apply", Montserrat24, 0xffffff);
        if (menu_ >= 0) {
            auto r = menuBox();
            ok &= c.RoundRect(340, r, 8, theme::control, 1, line);
            for (int i = 0; i < visible; ++i) {
                int value     = option(offset_ + i);
                bool selected = value == (menu_ == 0 ? y_ : m_);
                ok &= label(c, 341 + i, r.x + 13, r.y + 20 + i * rowHeight, std::to_string(value), theme::body,
                            selected ? 0x2196f3 : 0xffffff, Align::Left);
            }
        }
        return ok;
    }
};
}  // namespace
PanelPtr rtcPanel(hal::HalBase& devices, Notices& notices, uint32_t now)
{
    return std::make_unique<Rtc>(devices, notices, now);
}
}  // namespace tab5
