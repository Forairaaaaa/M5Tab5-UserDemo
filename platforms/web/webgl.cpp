#include "webgl.h"
#include <graphics/renderer.h>
#include <GLES3/gl3.h>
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
}  // namespace

void WebGL::open(const char* selector)
{
    EmscriptenWebGLContextAttributes attrs;
    emscripten_webgl_init_context_attributes(&attrs);
    attrs.majorVersion = 2;
    // Keep the last frame visible while the board is paused between selections.
    attrs.preserveDrawingBuffer = true;
    attrs.alpha = attrs.depth = attrs.stencil = attrs.antialias = false;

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
        _renderer.RenderDisplayList(list, target).status == render::RenderStatus::kOk)
        return true;
    fallback();
    return false;
}

void WebGL::fallback()
{
    if (*_renderer.LastError()) std::fprintf(stderr, "Switching to software rendering. %s\n", _renderer.LastError());
    _renderer.Shutdown();
    emscripten_webgl_destroy_context(_context);
    _context = 0;
}
