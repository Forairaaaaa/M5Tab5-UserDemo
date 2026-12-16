#pragma once

#include <graphics/backdrop.h>
#include <graphics/renderer.h>
#include <array>

namespace tab5 {

// The same RGB565 storage backs the clipped bands of both GPIO cards.
class CardShadow {
public:
    void switchCard();
    bool draw(render::Canvas& canvas, const uint16_t* source, uint16_t* pixels, float depth, Backdrop::Focus focus);

private:
    using Focus = Backdrop::Focus;
    Focus _last{}, _outgoing{};
    int _strength           = -1;
    uint32_t _version       = 0;
    const uint16_t* _source = nullptr;
    std::array<render::Rect, 16> _bands{};
    size_t _count = 0;
    void add(render::Rect box);
};

}  // namespace tab5
