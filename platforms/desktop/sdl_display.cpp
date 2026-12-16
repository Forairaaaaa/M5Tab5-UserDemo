#include "sdl_display.h"
#include <hal/board_variant.h>
#include <diagnostics.h>

using namespace mcui::render;

SdlDisplay::~SdlDisplay()
{
    if (texture_) SDL_DestroyTexture(texture_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    if (initialized_) SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

bool SdlDisplay::open()
{
    if (initialized_) return texture_ != nullptr;
    constexpr int w = tab5::screen.width, h = tab5::screen.height;
    initialized_ = SDL_InitSubSystem(SDL_INIT_VIDEO) == 0;
    if (initialized_) {
        window_ = SDL_CreateWindow(TAB5_BOARD_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, 0);
    }
    if (window_) renderer_ = SDL_CreateRenderer(window_, -1, 0);
    if (renderer_) texture_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!texture_) {
        APP_LOGE("sdl", "Open display: %s", SDL_GetError());
        return false;
    }
    pixels_.resize(w * h);
    return true;
}

Surface SdlDisplay::surface()
{
    return Surface::FromBytes(pixels_.data(), tab5::screen.width, tab5::screen.height, tab5::screen.width * 2,
                              PixelFormat::kRgb565);
}

bool SdlDisplay::poll(hal::Input& input)
{
    using Event = hal::Input;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        const auto time = e.common.timestamp;
        switch (e.type) {
            case SDL_QUIT:
                input = {Event::Quit, time};
                return true;
            case SDL_WINDOWEVENT:
                switch (e.window.event) {
                    case SDL_WINDOWEVENT_CLOSE:
                        input = {Event::Quit, time};
                        return true;
                    case SDL_WINDOWEVENT_FOCUS_LOST:
                        input = {Event::Cancel, time};
                        return true;
                    case SDL_WINDOWEVENT_EXPOSED:
                        input = {Event::Expose, time};
                        return true;
                }
                break;
            case SDL_RENDER_DEVICE_RESET:
                if (texture_) SDL_DestroyTexture(texture_);
                texture_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING,
                                             tab5::screen.width, tab5::screen.height);
                input    = {texture_ ? Event::Expose : Event::Quit, time};
                return true;
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                if (e.button.button != SDL_BUTTON_LEFT) break;
                input = {e.type == SDL_MOUSEBUTTONDOWN ? Event::Down : Event::Up, time, int16_t(e.button.x),
                         int16_t(e.button.y)};
                return true;
            case SDL_MOUSEMOTION:
                if (!(e.motion.state & SDL_BUTTON_LMASK)) break;
                input = {Event::Move, time, int16_t(e.motion.x), int16_t(e.motion.y)};
                return true;
        }
    }
    return false;
}

void SdlDisplay::BeginFrame(const Rect&)
{
    ok_ = true;
}

void SdlDisplay::Present(const Rect& area, const Surface& src)
{
    SDL_Rect region{area.x, area.y, area.width, area.height};
    if (SDL_UpdateTexture(texture_, &region, src.pixels, src.stride_bytes) != 0) ok_ = false;
}

void SdlDisplay::EndFrame()
{
    if (ok_ && SDL_RenderCopy(renderer_, texture_, nullptr, nullptr) == 0) {
        SDL_RenderPresent(renderer_);
    } else {
        APP_LOGE("sdl", "Present frame: %s", SDL_GetError());
        ok_ = false;
    }
}
