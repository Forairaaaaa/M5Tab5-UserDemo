#include "webgl.h"
#include <graphics/renderer.h>
#include <GLES3/gl3.h>
#include <emscripten.h>
#include <cmath>
#include <cstdio>

namespace {
using namespace mcui;

// Bind the GLES3 entry points directly. Dynamic GL lookup pulls in the entire WebGL API.
const backend::GlApi api{
    .CreateShader            = glCreateShader,
    .ShaderSource            = glShaderSource,
    .CompileShader           = glCompileShader,
    .GetShaderiv             = glGetShaderiv,
    .GetShaderInfoLog        = glGetShaderInfoLog,
    .DeleteShader            = glDeleteShader,
    .CreateProgram           = glCreateProgram,
    .AttachShader            = glAttachShader,
    .LinkProgram             = glLinkProgram,
    .GetProgramiv            = glGetProgramiv,
    .GetProgramInfoLog       = glGetProgramInfoLog,
    .DeleteProgram           = glDeleteProgram,
    .UseProgram              = glUseProgram,
    .GetUniformLocation      = glGetUniformLocation,
    .Uniform1i               = glUniform1i,
    .Uniform1f               = glUniform1f,
    .Uniform2f               = glUniform2f,
    .Uniform4f               = glUniform4f,
    .GenVertexArrays         = glGenVertexArrays,
    .DeleteVertexArrays      = glDeleteVertexArrays,
    .BindVertexArray         = glBindVertexArray,
    .GenBuffers              = glGenBuffers,
    .DeleteBuffers           = glDeleteBuffers,
    .BindBuffer              = glBindBuffer,
    .BufferData              = glBufferData,
    .EnableVertexAttribArray = glEnableVertexAttribArray,
    .VertexAttribPointer     = glVertexAttribPointer,
    .DrawArrays              = glDrawArrays,
    .DrawElements            = glDrawElements,
    .GenTextures             = glGenTextures,
    .DeleteTextures          = glDeleteTextures,
    .ActiveTexture           = glActiveTexture,
    .BindSampler             = glBindSampler,
    .BindTexture             = glBindTexture,
    .TexParameteri           = glTexParameteri,
    .TexImage2D              = glTexImage2D,
    .TexSubImage2D           = glTexSubImage2D,
    .PixelStorei             = glPixelStorei,
    .GenFramebuffers         = glGenFramebuffers,
    .DeleteFramebuffers      = glDeleteFramebuffers,
    .BindFramebuffer         = glBindFramebuffer,
    .FramebufferTexture2D    = glFramebufferTexture2D,
    .CheckFramebufferStatus  = glCheckFramebufferStatus,
    .BlitFramebuffer         = glBlitFramebuffer,
    .GetIntegerv             = glGetIntegerv,
    .GetError                = glGetError,
    .Viewport                = glViewport,
    .Scissor                 = glScissor,
    .Enable                  = glEnable,
    .Disable                 = glDisable,
    .BlendFuncSeparate       = glBlendFuncSeparate,
    .BlendEquationSeparate   = glBlendEquationSeparate,
    .ClearColor              = glClearColor,
    .Clear                   = glClear,
    .ColorMask               = glColorMask,
    .ReadPixels              = glReadPixels,
};

// The browser projects the LCD after WebGL has resolved its multisample buffer.
// Filter fine wiring and text before that last, bilinear sampling step.
GLuint make_filter()
{
    const auto program = glCreateProgram();
    auto attach        = [program](GLenum type, const char* source) {
        const auto shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        glAttachShader(program, shader);
        glDeleteShader(shader);
    };
    attach(GL_VERTEX_SHADER, R"(#version 300 es
        out vec2 uv;
        void main() {
            uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
            gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
        })");
    attach(GL_FRAGMENT_SHADER, R"(#version 300 es
        precision highp float;
        in vec2 uv;
        uniform sampler2D lcd;
        uniform float level;
        out vec4 color;
        void main() {
            color = textureLod(lcd, uv, level);
        })");
    glLinkProgram(program);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked) return program;
    glDeleteProgram(program);
    return 0;
}
}  // namespace

void WebGL::open(const char* selector)
{
    EmscriptenWebGLContextAttributes attrs;
    emscripten_webgl_init_context_attributes(&attrs);
    attrs.majorVersion = 2;
    // Keep the last frame visible while the board is paused between selections.
    attrs.preserveDrawingBuffer = true;
    attrs.alpha = attrs.depth = attrs.stencil = false;
    attrs.antialias                           = true;

    _context = emscripten_webgl_create_context(selector, &attrs);
    if (_context <= 0) return;
    if (emscripten_webgl_make_context_current(_context) != EMSCRIPTEN_RESULT_SUCCESS ||
        _renderer.Init(api) != render::RenderStatus::kOk)
        fallback();
}

bool WebGL::present(const render::DisplayList& list)
{
    if (_context <= 0) return false;
    constexpr backend::GlesFrameTarget target{
        .width = tab5::screen.width, .height = tab5::screen.height, .clear_color = render::Color::FromHex(0xffffff)};
    if (!emscripten_is_webgl_context_lost(_context) &&
        _renderer.RenderDisplayList(list, target).status == render::RenderStatus::kOk) {
        filterMinification();
        return true;
    }
    fallback();
    return false;
}

void WebGL::filterMinification()
{
    const auto width = EM_ASM_INT({ return Math.round(Module['canvas'].clientWidth * devicePixelRatio); });
    if (width <= 0 || width >= tab5::screen.width) return;
    // Reserve part of the footprint for the compositor so small type stays legible.
    const float level = std::log2(float(tab5::screen.width) / width) - .4f;
    if (level <= 0) return;
    const bool first = !_screen;
    if (first) {
        _filter = make_filter();
        glGenTextures(1, &_screen);
        glBindTexture(GL_TEXTURE_2D, _screen);
        // The opaque default framebuffer is RGB. WebGL checks the copy format strictly.
        glTexStorage2D(GL_TEXTURE_2D, 4, GL_RGB8, tab5::screen.width, tab5::screen.height);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (_filter) _level = glGetUniformLocation(_filter, "level");
    }
    if (!_filter) return;
    glBindTexture(GL_TEXTURE_2D, _screen);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, tab5::screen.width, tab5::screen.height);
    glGenerateMipmap(GL_TEXTURE_2D);
    // If an implementation rejects this copy, keep displaying the unfiltered framebuffer.
    if (first && glGetError() != GL_NO_ERROR) {
        glBindTexture(GL_TEXTURE_2D, 0);
        glDeleteProgram(_filter);
        _filter = 0;
        return;
    }
    glUseProgram(_filter);
    glUniform1f(_level, level);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void WebGL::fallback()
{
    if (*_renderer.LastError()) std::fprintf(stderr, "Switching to software rendering. %s\n", _renderer.LastError());
    if (_screen) glDeleteTextures(1, &_screen);
    if (_filter) glDeleteProgram(_filter);
    _renderer.Shutdown();
    emscripten_webgl_destroy_context(_context);
    _context = 0;
}
