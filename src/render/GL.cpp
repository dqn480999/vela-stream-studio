#include "render/GL.hpp"

#include "core/Log.hpp"

#include <SDL2/SDL.h>

PFNGLGENBUFFERSPROC vela_glGenBuffers = nullptr;
PFNGLBINDBUFFERPROC vela_glBindBuffer = nullptr;
PFNGLBUFFERDATAPROC vela_glBufferData = nullptr;
PFNGLBUFFERSUBDATAPROC vela_glBufferSubData = nullptr;
PFNGLDELETEBUFFERSPROC vela_glDeleteBuffers = nullptr;
PFNGLCREATESHADERPROC vela_glCreateShader = nullptr;
PFNGLSHADERSOURCEPROC vela_glShaderSource = nullptr;
PFNGLCOMPILESHADERPROC vela_glCompileShader = nullptr;
PFNGLGETSHADERIVPROC vela_glGetShaderiv = nullptr;
PFNGLGETSHADERINFOLOGPROC vela_glGetShaderInfoLog = nullptr;
PFNGLCREATEPROGRAMPROC vela_glCreateProgram = nullptr;
PFNGLATTACHSHADERPROC vela_glAttachShader = nullptr;
PFNGLLINKPROGRAMPROC vela_glLinkProgram = nullptr;
PFNGLGETPROGRAMIVPROC vela_glGetProgramiv = nullptr;
PFNGLGETPROGRAMINFOLOGPROC vela_glGetProgramInfoLog = nullptr;
PFNGLUSEPROGRAMPROC vela_glUseProgram = nullptr;
PFNGLDELETESHADERPROC vela_glDeleteShader = nullptr;
PFNGLDELETEPROGRAMPROC vela_glDeleteProgram = nullptr;
PFNGLGETUNIFORMLOCATIONPROC vela_glGetUniformLocation = nullptr;
PFNGLUNIFORM1IPROC vela_glUniform1i = nullptr;
PFNGLUNIFORM1FPROC vela_glUniform1f = nullptr;
PFNGLUNIFORM4FPROC vela_glUniform4f = nullptr;
PFNGLUNIFORMMATRIX4FVPROC vela_glUniformMatrix4fv = nullptr;
PFNGLGENVERTEXARRAYSPROC vela_glGenVertexArrays = nullptr;
PFNGLBINDVERTEXARRAYPROC vela_glBindVertexArray = nullptr;
PFNGLDELETEVERTEXARRAYSPROC vela_glDeleteVertexArrays = nullptr;
PFNGLENABLEVERTEXATTRIBARRAYPROC vela_glEnableVertexAttribArray = nullptr;
PFNGLVERTEXATTRIBPOINTERPROC vela_glVertexAttribPointer = nullptr;
PFNGLACTIVETEXTUREPROC vela_glActiveTexture = nullptr;
PFNGLGENERATEMIPMAPPROC vela_glGenerateMipmap = nullptr;
PFNGLGENFRAMEBUFFERSPROC vela_glGenFramebuffers = nullptr;
PFNGLBINDFRAMEBUFFERPROC vela_glBindFramebuffer = nullptr;
PFNGLFRAMEBUFFERTEXTURE2DPROC vela_glFramebufferTexture2D = nullptr;
PFNGLCHECKFRAMEBUFFERSTATUSPROC vela_glCheckFramebufferStatus = nullptr;
PFNGLDELETEFRAMEBUFFERSPROC vela_glDeleteFramebuffers = nullptr;

namespace {

template <typename T>
bool load(T& target, const char* name)
{
    target = reinterpret_cast<T>(SDL_GL_GetProcAddress(name));
    if (!target) {
        vela::log::error("Missing OpenGL function: %s", name);
        return false;
    }
    return true;
}

}

bool velaGlLoad()
{
    bool ok = true;
    ok = load(vela_glGenBuffers, "glGenBuffers") && ok;
    ok = load(vela_glBindBuffer, "glBindBuffer") && ok;
    ok = load(vela_glBufferData, "glBufferData") && ok;
    ok = load(vela_glBufferSubData, "glBufferSubData") && ok;
    ok = load(vela_glDeleteBuffers, "glDeleteBuffers") && ok;
    ok = load(vela_glCreateShader, "glCreateShader") && ok;
    ok = load(vela_glShaderSource, "glShaderSource") && ok;
    ok = load(vela_glCompileShader, "glCompileShader") && ok;
    ok = load(vela_glGetShaderiv, "glGetShaderiv") && ok;
    ok = load(vela_glGetShaderInfoLog, "glGetShaderInfoLog") && ok;
    ok = load(vela_glCreateProgram, "glCreateProgram") && ok;
    ok = load(vela_glAttachShader, "glAttachShader") && ok;
    ok = load(vela_glLinkProgram, "glLinkProgram") && ok;
    ok = load(vela_glGetProgramiv, "glGetProgramiv") && ok;
    ok = load(vela_glGetProgramInfoLog, "glGetProgramInfoLog") && ok;
    ok = load(vela_glUseProgram, "glUseProgram") && ok;
    ok = load(vela_glDeleteShader, "glDeleteShader") && ok;
    ok = load(vela_glDeleteProgram, "glDeleteProgram") && ok;
    ok = load(vela_glGetUniformLocation, "glGetUniformLocation") && ok;
    ok = load(vela_glUniform1i, "glUniform1i") && ok;
    ok = load(vela_glUniform1f, "glUniform1f") && ok;
    ok = load(vela_glUniform4f, "glUniform4f") && ok;
    ok = load(vela_glUniformMatrix4fv, "glUniformMatrix4fv") && ok;
    ok = load(vela_glGenVertexArrays, "glGenVertexArrays") && ok;
    ok = load(vela_glBindVertexArray, "glBindVertexArray") && ok;
    ok = load(vela_glDeleteVertexArrays, "glDeleteVertexArrays") && ok;
    ok = load(vela_glEnableVertexAttribArray, "glEnableVertexAttribArray") && ok;
    ok = load(vela_glVertexAttribPointer, "glVertexAttribPointer") && ok;
    ok = load(vela_glActiveTexture, "glActiveTexture") && ok;
    ok = load(vela_glGenerateMipmap, "glGenerateMipmap") && ok;
    ok = load(vela_glGenFramebuffers, "glGenFramebuffers") && ok;
    ok = load(vela_glBindFramebuffer, "glBindFramebuffer") && ok;
    ok = load(vela_glFramebufferTexture2D, "glFramebufferTexture2D") && ok;
    ok = load(vela_glCheckFramebufferStatus, "glCheckFramebufferStatus") && ok;
    ok = load(vela_glDeleteFramebuffers, "glDeleteFramebuffers") && ok;
    return ok;
}
