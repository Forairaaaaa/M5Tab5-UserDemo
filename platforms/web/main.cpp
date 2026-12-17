#include <app.h>
#include <common/simulated_hal.h>
#include <emscripten.h>
#include <wasm_backend.h>
#include <queue>
#ifdef TAB5_CARD_WARP
#include <graphics/card_warp.h>
#endif

namespace {
using namespace mcui::render;
using hal::Input;
using tab5::screen;

uint32_t ticks()
{
    return static_cast<uint32_t>(static_cast<uint64_t>(emscripten_get_now()));
}

class WebHal final : public SimulatedHal {
public:
    std::string type() override
    {
        return "Web";
    }

    uint32_t millis() override
    {
        return ticks();
    }

    bool mountSdCard() override
    {
        return true;
    }

    std::vector<FileEntry_t> scanSdCard(const std::string&) override
    {
        std::vector<FileEntry_t> files{{"DCIM", true},
                                       {"Music", true},
                                       {"Recordings", true},
                                       {"Microphone_Test_2026-12-16_16-30-00_stereo.wav", false}};
        for (int i = 1; i <= 20; ++i) {
            files.push_back({"Capture_" + std::to_string(1000 + i) + ".jpg", false});
        }
        return files;
    }
};

class WebDisplay final : public tab5::Display, public hal::InputSource {
public:
    Surface surface()
    {
        return Surface::FromBytes(_pixels.data(), screen.width, screen.height, screen.width * 2, PixelFormat::kRgb565);
    }

    void BeginFrame(const Rect& dirty) override
    {
        _backend.BeginFrame(dirty);
    }

    void Present(const Rect& area, const Surface& src) override
    {
        _backend.Present(area, src);
    }

    void EndFrame() override
    {
        _backend.EndFrame();
        for (size_t i = 0; i < _backend.LastFrameDirtyRectCount(); ++i) {
            const auto& r = _backend.LastFrameDirtyRects()[i];
            EM_ASM(
                { Module['paint'](HEAPU8.buffer, $0, $1, $2, $3, $4); }, _backend.RgbaFramebuffer(), r.x, r.y, r.width,
                r.height);
        }
    }

    bool presented() const override
    {
        return _backend.RgbaFramebuffer() != nullptr;
    }

    void push(Input event)
    {
        _events.push(event);
    }

    bool poll(Input& event) override
    {
        if (_events.empty()) return false;
        event = _events.front();
        _events.pop();
        return true;
    }

private:
    mcui::backend::WasmBackend _backend{Caps()};
    std::array<uint16_t, screen.Area()> _pixels{};
    std::queue<Input> _events;
};

WebDisplay display;
}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void web_input(int kind, int x, int y)
{
    display.push({static_cast<Input::Kind>(kind), ticks(), int16_t(x), int16_t(y)});
}

int main()
{
    hal::Inject(std::make_unique<WebHal>());
    static tab5::Renderer renderer(display, display.surface());
    const bool reduced = EM_ASM_INT({ return window.matchMedia('(prefers-reduced-motion: reduce)').matches; });
#ifdef TAB5_CARD_WARP
    tab5::CardWarp::enabled = !reduced;
#endif
    static tab5::App app(*GetHAL(), display, renderer,
                         reduced ? tab5::BootView::ReducedMotion : tab5::BootView::Window);
    EM_ASM(
        { Module['bindPointer'](Module['_web_input'], $0, $1, $2, $3); }, Input::Down, Input::Move, Input::Up,
        Input::Cancel);
    emscripten_set_main_loop(
        [] {
            if (!app.update()) emscripten_cancel_main_loop();
        },
        0, false);
    return 0;
}
