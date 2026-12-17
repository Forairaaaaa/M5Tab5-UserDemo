#pragma once

#include <emscripten/html5_webgl.h>
#include <gles_backend.h>

class WebGL {
public:
    void open(const char* selector);
    bool present(const mcui::render::DisplayList& list);

private:
    void filterMinification();
    void fallback();
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE _context = 0;
    mcui::backend::GlesRenderer _renderer;
    unsigned _filter = 0;
    unsigned _screen = 0;
    int _level       = -1;
};
