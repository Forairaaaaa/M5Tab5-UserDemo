#include <views/panels/panel.h>
#include <widgets/scroll.h>
#include <audio/tones.h>

namespace tab5 {
namespace {
using namespace mcui::render;
constexpr Rect logBox{400, 161, 600, 333}, send{671, 510, 314, 48};
constexpr int lineHeight = 23;
constexpr size_t limit   = 4096;

class Serial final : public Panel {
public:
    Serial(hal::HalBase& b, Notices& n, uint32_t now)
        : Panel(b, n, {centered(497, 5, 75, 75), centered(60, 0, 643, 435)}, now, nullptr)
    {
    }

private:
    std::string text_;
    std::vector<uint16_t> lines_{0};
    int offset_ = 0, initial_ = 0;
    int height() const
    {
        return 20 + lineHeight * lines_.size();
    }
    int bottom() const
    {
        return std::max(0, height() - logBox.height);
    }
    void append(std::string_view data)
    {
        // Keep the newest bytes like the device queue. Treat CRLF as one line break.
        if (data.size() > limit) data.remove_prefix(data.size() - limit);
        for (unsigned char byte : data) {
            if (byte == '\r') continue;
            text_ += byte == '\n' || (byte >= 32 && byte <= 126) ? char(byte) : '?';
        }
        if (text_.size() > limit) text_.erase(0, text_.size() - limit);
        lines_.resize(1);
        int width = 0;
        for (size_t i = 0; i < text_.size(); ++i) {
            if (text_[i] == '\n') {
                lines_.push_back(i + 1);
                width = 0;
                continue;
            }
            int glyph = Montserrat18.MeasureText(text_.data() + i, 1).width;
            if (width + glyph > 575) {
                lines_.push_back(i);
                width = 0;
            }
            width += glyph;
        }
        offset_ = bottom();
    }
    bool tick(uint32_t) override
    {
        auto bytes = devices_.uartMonitorRead();
        if (bytes.empty()) return false;
        append(bytes);
        return true;
    }
    void press(const hal::Input&) override
    {
        initial_ = offset_;
    }
    void drag(const hal::Input& e) override
    {
        if (inside(logBox, start_)) offset_ = std::clamp(initial_ + start_.y - e.y, 0, bottom());
    }
    void click(const hal::Input& e) override
    {
        if (!inside(send, e) || !inside(send, start_)) return;
        audio::play_next_tone_progression();
        append("<<< Hello M5Stack!\n");
        devices_.uartMonitorSend("Hello M5Stack!");
    }
    bool content(Canvas& c) const override
    {
        bool ok = c.RoundRect(210, logBox, 10, Color::FromHex(0x383838));
        ok &= c.RoundRect(211, send, 18, Color::FromHex(0x616161));
        ok &= label(c, 212, 828, 534, "Send \"Hello M5Stack!\"", theme::body, 0xe7e7e7);
        ok &= label(c, 213, 426, 521, "Port: RS485", Montserrat18, 0xdedede, Align::Left);
        ok &= label(c, 214, 426, 543, "Baud: 115200", Montserrat18, 0xdedede, Align::Left);
        if (!c.PushClip({410, 167, 578, 321})) return false;
        uint32_t id = 220;
        for (size_t i = offset_ / lineHeight; i < lines_.size(); ++i) {
            int y = 182 + int(i) * lineHeight - offset_;
            if (y - 11 >= logBox.Bottom()) break;
            size_t end = i + 1 < lines_.size() ? lines_[i + 1] : text_.size();
            if (end > lines_[i] && text_[end - 1] == '\n') --end;
            ok &= label(c, id++, 411, y, text_.substr(lines_[i], end - lines_[i]), Montserrat18, 0xfafafa, Align::Left);
        }
        c.PopClip();
        return ok && scrollbar(c, 250, logBox, height(), offset_);
    }
};
}  // namespace
PanelPtr serialPanel(hal::HalBase& b, Notices& n, uint32_t now)
{
    return std::make_unique<Serial>(b, n, now);
}
}  // namespace tab5
