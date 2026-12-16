#pragma once

#include "gaussian.h"
#include <graphics/backdrop.h>
#include <graphics/renderer.h>
#include <array>

namespace tab5 {

// The same RGB565 storage backs the clipped bands of both GPIO cards.
class CardShadow {
public:
    static void prepare();
    void switchCard();
    bool draw(render::Canvas& canvas, Gaussian& blur, uint16_t* pixels, float depth, Backdrop::Focus focus,
              float quality);

private:
    using Focus = Backdrop::Focus;
    Focus _last{}, _outgoing{};
    int _quality      = -1;
    int _strength     = -1;
    uint32_t _version = 0;
    std::array<render::Rect, 32> _bands{};
    size_t _count = 0;
    void add(render::Rect box, bool opaque);
};

}  // namespace tab5
