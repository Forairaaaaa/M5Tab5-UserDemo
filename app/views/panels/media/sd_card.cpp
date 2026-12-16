#include <views/panels/panel.h>
#include <widgets/scroll.h>
#include <assets/file_icons.h>

namespace tab5 {
namespace {
using namespace mcui::render;
constexpr Rect list{333, 249, 535, 345};
constexpr int row = 42;
class Files final : public Panel {
public:
    Files(hal::HalBase& b, Notices& n, uint32_t now)
        : Panel(b, n, {centered(-46, 300, 75, 75), centered(-40, 43, 566, 411)}, now, "SD-Card File Scan")
    {
    }

private:
    enum { Scanning, Missing, Loaded } state_ = Scanning;
    std::vector<hal::HalBase::FileEntry_t> files_;
    int x_ = 0, y_ = 0, initial_x_ = 0, initial_y_ = 0, max_x_ = 0;
    int height() const
    {
        return files_.size() * row + 12;
    }
    bool tick(uint32_t) override
    {
        if (state_ != Scanning) return false;
        if (!devices_.mountSdCard()) {
            state_ = Missing;
            return true;
        }
        files_ = devices_.scanSdCard("/");
        devices_.unmountSdCard();
        state_ = Loaded;
        for (const auto& file : files_) {
            const int w = Montserrat24.MeasureText(file.name.data(), file.name.size()).width;
            max_x_      = std::max(max_x_, w - 454);
        }
        return true;
    }
    void press(const hal::Input&) override
    {
        initial_x_ = x_;
        initial_y_ = y_;
    }
    void drag(const hal::Input& e) override
    {
        if (!inside(list, start_)) return;
        x_ = std::clamp(initial_x_ + start_.x - e.x, 0, max_x_);
        y_ = std::clamp(initial_y_ + start_.y - e.y, 0, std::max(0, height() - list.height));
    }
    bool content(Canvas& c) const override
    {
        bool ok = c.RoundRect(210, list, 10, Color::FromHex(0x393939));
        if (state_ == Missing)
            return ok && label(c, 211, 600, 349, "SD Card not mounted.", Montserrat24, 0xfd4444) &&
                   label(c, 212, 600, 409, "Please insert SD Card and reboot.", Montserrat24, 0xfd4444);
        if (files_.empty())
            return ok &&
                   label(c, 211, 600, 379, state_ == Scanning ? "Scanning SD Card ..." : "No files found on SD Card.",
                         Montserrat24, 0xfafafa);
        if (!c.PushClip({341, 255, 513, 333})) return false;
        // Only emit visible rows. A horizontal drag reveals the end of a long name.
        int id = 220;
        for (int i = y_ / row; i < int(files_.size()); ++i) {
            const int top = 261 + i * row - y_;
            if (top >= list.Bottom()) break;
            const auto& entry = files_[i];
            auto color        = entry.isDir ? theme::folder : theme::file;
            ok &= c.AlphaMask(id++, {int16_t(357 - x_), int16_t(top + 2)},
                              entry.isDir ? assets::folder_icon : assets::file_icon, color);
            ok &= c.Text(id++, {int16_t(393 - x_), int16_t(top)}, entry.name.c_str(), Montserrat24, color);
        }
        c.PopClip();
        return ok && scrollbar(c, 250, list, height(), y_);
    }
};
}  // namespace
PanelPtr sdPanel(hal::HalBase& b, Notices& n, uint32_t now)
{
    return std::make_unique<Files>(b, n, now);
}
}  // namespace tab5
