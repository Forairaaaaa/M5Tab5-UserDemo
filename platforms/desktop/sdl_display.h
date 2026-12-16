#pragma once

#include <hal/input.h>
#include <graphics/renderer.h>
#include <SDL2/SDL.h>
#include <vector>

class SdlDisplay final : public tab5::Display, public hal::InputSource {
public:
    SdlDisplay() = default;
    ~SdlDisplay() override;
    SdlDisplay(const SdlDisplay&)            = delete;
    SdlDisplay& operator=(const SdlDisplay&) = delete;

    bool open();
    tab5::render::Surface surface();
    bool poll(hal::Input& event) override;
    void BeginFrame(const tab5::render::Rect&) override;
    void Present(const tab5::render::Rect& area, const tab5::render::Surface& src) override;
    void EndFrame() override;
    bool presented() const override
    {
        return ok_;
    }

private:
    SDL_Window* window_     = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_   = nullptr;
    std::vector<uint16_t> pixels_;
    bool initialized_ = false;
    bool ok_          = false;
};
