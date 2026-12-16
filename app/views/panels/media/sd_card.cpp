#include <views/panels/panel.h>
#include <widgets/scroll.h>
#include <assets/file_icons.h>

namespace tab5 {

namespace {

using namespace mcui::render;

constexpr Rect _list_area{333, 249, 535, 345};
constexpr int _row_height = 42;

class SdCardScanWindow final : public Panel {
public:
    SdCardScanWindow(hal::HalBase& devices, Notices& notices, uint32_t now)
        : Panel(devices, notices, {centered(-46, 300, 75, 75), centered(-40, 43, 566, 411), Skeleton::List}, now,
                "SD-Card File Scan")
    {
    }

private:
    enum { Scanning, Missing, Loaded } _state = Scanning;

    std::vector<hal::HalBase::FileEntry_t> _files;
    int _scroll_x     = 0;
    int _scroll_y     = 0;
    int _initial_x    = 0;
    int _initial_y    = 0;
    int _max_scroll_x = 0;

    int height() const
    {
        return _files.size() * _row_height + 12;
    }

    bool onUpdate(uint32_t) override
    {
        if (_state != Scanning) {
            return false;
        }
        if (!_devices.mountSdCard()) {
            _state = Missing;
            return true;
        }
        _files = _devices.scanSdCard("/");
        _devices.unmountSdCard();
        _state = Loaded;
        for (const auto& file : _files) {
            const int text_width = Montserrat24.MeasureText(file.name.data(), file.name.size()).width;
            _max_scroll_x        = std::max(_max_scroll_x, text_width - 454);
        }
        return true;
    }

    void onPress(const hal::Input&) override
    {
        _initial_x = _scroll_x;
        _initial_y = _scroll_y;
    }

    void onDrag(const hal::Input& event) override
    {
        if (!inside(_list_area, _press_start)) {
            return;
        }
        _scroll_x = std::clamp(_initial_x + _press_start.x - event.x, 0, _max_scroll_x);
        _scroll_y = std::clamp(_initial_y + _press_start.y - event.y, 0, std::max(0, height() - _list_area.height));
    }

    bool onDraw(Canvas& canvas) const override
    {
        bool ok = canvas.RoundRect(210, _list_area, 20, Color::FromHex(0x393939));
        if (_state == Missing) {
            return ok && label(canvas, 211, 600, 349, "SD Card not mounted.", Montserrat24, 0xfd4444) &&
                   label(canvas, 212, 600, 409, "Please insert SD Card and reboot.", Montserrat24, 0xfd4444);
        }
        if (_files.empty()) {
            return ok && label(canvas, 211, 600, 379,
                               _state == Scanning ? "Scanning SD Card ..." : "No files found on SD Card.", Montserrat24,
                               0xfafafa);
        }
        if (!pushClip(canvas, {341, 255, 513, 333})) {
            return false;
        }
        // Only emit visible rows. A horizontal drag reveals the end of a long name.
        int id = 220;
        for (int i = _scroll_y / _row_height; i < int(_files.size()); ++i) {
            const int top = 261 + i * _row_height - _scroll_y;
            if (top >= _list_area.Bottom()) {
                break;
            }
            const auto& entry = _files[i];
            auto color        = entry.isDir ? theme::folder : theme::file;
            ok &= canvas.AlphaMask(id++, {int16_t(357 - _scroll_x), int16_t(top + 2)},
                                   entry.isDir ? assets::folder_icon : assets::file_icon, color);
            ok &= canvas.Text(id++, {int16_t(393 - _scroll_x), int16_t(top)}, entry.name.c_str(), Montserrat24, color);
        }
        canvas.PopClip();
        return ok && scrollbar(canvas, 250, _list_area, height(), _scroll_y, 16);
    }
};

}  // namespace

PanelPtr sdPanel(hal::HalBase& devices, Notices& notices, uint32_t now)
{
    return std::make_unique<SdCardScanWindow>(devices, notices, now);
}

}  // namespace tab5
