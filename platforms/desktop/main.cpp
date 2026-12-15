/*
 * SPDX-FileCopyrightText: 2025 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal/hal_desktop.h"
#include "sdl_display.h"
#include <ui/core/runtime.h>
#include <memory>

int main()
{
    SdlDisplay display;
    if (!display.open()) return 1;
    auto renderer = std::make_unique<ui::Renderer>(display, display.surface());
    hal::Inject(std::make_unique<HalDesktop>());
    {
        ui::Runtime app(*GetHAL(), display, *renderer);
        while (app.update()) SDL_Delay(4);
    }
    hal::Destroy();
    return 0;
}
