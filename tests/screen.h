#pragma once

#include <ui/core/renderer.h>
#include <memory>
#include <vector>

struct TestScreen final : ui::Display {
    using Pixels  = std::vector<uint16_t>;
    using Rect    = mcui::render::Rect;
    using Surface = mcui::render::Surface;

    Pixels pixels                          = Pixels(ui::screen.Area());
    std::unique_ptr<ui::Renderer> renderer = std::make_unique<ui::Renderer>(
        *this, Surface::FromBytes(pixels.data(), ui::screen.width, ui::screen.height, ui::screen.width * 2,
                                  mcui::render::PixelFormat::kRgb565));

    void Present(const Rect&, const Surface&) override
    {
    }
    bool presented() const override
    {
        return true;
    }
    Pixels region(Rect box) const
    {
        Pixels image;
        for (int row = box.y; row < box.Bottom(); ++row) {
            const auto first = pixels.begin() + row * ui::screen.width + box.x;
            image.insert(image.end(), first, first + box.width);
        }
        return image;
    }
};
