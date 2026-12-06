#pragma once

// OpenGL access shared by desktop (GL 3.3 core) and Android (GLES 3.0).
// The engine only uses the common subset of the two APIs.
//
// Desktop: types/enums come from the Khronos header; each function is a pointer resolved
// at runtime and exposed under its standard name. Android: linked directly against GLESv3.

#include "core/Platform.h"

#if defined(HM_GLES)
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

namespace hm::gl {
using ProcLoader = void* (*)(const char* name);
inline bool load(ProcLoader) { return true; }
}  // namespace hm::gl

#else
#include <GL/glcorearb.h>

#define HM_GL_FUNCTIONS(X)                                                                     \
    X(PFNGLGETSTRINGPROC, glGetString)                                                         \
    X(PFNGLGETERRORPROC, glGetError)                                                           \
    X(PFNGLVIEWPORTPROC, glViewport)                                                           \
    X(PFNGLCLEARPROC, glClear)                                                                 \
    X(PFNGLCLEARCOLORPROC, glClearColor)                                                       \
    X(PFNGLENABLEPROC, glEnable)                                                               \
    X(PFNGLDISABLEPROC, glDisable)                                                             \
    X(PFNGLBLENDFUNCPROC, glBlendFunc)                                                         \
    X(PFNGLDEPTHFUNCPROC, glDepthFunc)                                                         \
    X(PFNGLDEPTHMASKPROC, glDepthMask)                                                         \
    X(PFNGLCULLFACEPROC, glCullFace)                                                           \
    X(PFNGLPOLYGONOFFSETPROC, glPolygonOffset)                                                 \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays)                                                       \
    X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced)                                     \
    X(PFNGLDRAWELEMENTSINSTANCEDPROC, glDrawElementsInstanced)                                 \
    X(PFNGLREADPIXELSPROC, glReadPixels)                                                       \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei)                                                     \
    X(PFNGLGENTEXTURESPROC, glGenTextures)                                                     \
    X(PFNGLDELETETEXTURESPROC, glDeleteTextures)                                               \
    X(PFNGLBINDTEXTUREPROC, glBindTexture)                                                     \
    X(PFNGLTEXIMAGE2DPROC, glTexImage2D)                                                       \
    X(PFNGLTEXPARAMETERIPROC, glTexParameteri)                                                 \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                                                 \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                                             \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)                                       \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                                             \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)                                   \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)                               \
    X(PFNGLDRAWBUFFERSPROC, glDrawBuffers)                                                     \
    X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer)                                             \
    X(PFNGLGETINTEGERVPROC, glGetIntegerv)                                                     \
    X(PFNGLGETSTRINGIPROC, glGetStringi)                                                       \
    X(PFNGLCOLORMASKPROC, glColorMask)                                                         \
    X(PFNGLREADBUFFERPROC, glReadBuffer)                                                       \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                                                       \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                                                 \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                                                       \
    X(PFNGLBUFFERDATAPROC, glBufferData)                                                       \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)                                                 \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                                             \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)                                       \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                                             \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)                             \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)                                     \
    X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor)                                     \
    X(PFNGLCREATESHADERPROC, glCreateShader)                                                   \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                                                   \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                                                   \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                                                 \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                                                     \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                                           \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                                                 \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                                                 \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                                                   \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                                     \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                                                   \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                                         \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                                                       \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                                       \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                                                         \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                                                         \
    X(PFNGLUNIFORM2FPROC, glUniform2f)                                                         \
    X(PFNGLUNIFORM3FPROC, glUniform3f)                                                         \
    X(PFNGLUNIFORM4FPROC, glUniform4f)                                                         \
    X(PFNGLUNIFORM3FVPROC, glUniform3fv)                                                       \
    X(PFNGLUNIFORM4FVPROC, glUniform4fv)                                                       \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)

#define HM_GL_DECLARE(type, name) extern type hm_##name;
HM_GL_FUNCTIONS(HM_GL_DECLARE)
#undef HM_GL_DECLARE

// Route standard names to our pointers.
#define glGetString hm_glGetString
#define glGetError hm_glGetError
#define glViewport hm_glViewport
#define glClear hm_glClear
#define glClearColor hm_glClearColor
#define glEnable hm_glEnable
#define glDisable hm_glDisable
#define glBlendFunc hm_glBlendFunc
#define glDepthFunc hm_glDepthFunc
#define glDepthMask hm_glDepthMask
#define glCullFace hm_glCullFace
#define glPolygonOffset hm_glPolygonOffset
#define glDrawArrays hm_glDrawArrays
#define glDrawArraysInstanced hm_glDrawArraysInstanced
#define glDrawElementsInstanced hm_glDrawElementsInstanced
#define glReadPixels hm_glReadPixels
#define glPixelStorei hm_glPixelStorei
#define glGenTextures hm_glGenTextures
#define glDeleteTextures hm_glDeleteTextures
#define glBindTexture hm_glBindTexture
#define glTexImage2D hm_glTexImage2D
#define glTexParameteri hm_glTexParameteri
#define glActiveTexture hm_glActiveTexture
#define glGenFramebuffers hm_glGenFramebuffers
#define glDeleteFramebuffers hm_glDeleteFramebuffers
#define glBindFramebuffer hm_glBindFramebuffer
#define glFramebufferTexture2D hm_glFramebufferTexture2D
#define glCheckFramebufferStatus hm_glCheckFramebufferStatus
#define glDrawBuffers hm_glDrawBuffers
#define glBlitFramebuffer hm_glBlitFramebuffer
#define glGetIntegerv hm_glGetIntegerv
#define glGetStringi hm_glGetStringi
#define glColorMask hm_glColorMask
#define glReadBuffer hm_glReadBuffer
#define glGenBuffers hm_glGenBuffers
#define glDeleteBuffers hm_glDeleteBuffers
#define glBindBuffer hm_glBindBuffer
#define glBufferData hm_glBufferData
#define glBufferSubData hm_glBufferSubData
#define glGenVertexArrays hm_glGenVertexArrays
#define glDeleteVertexArrays hm_glDeleteVertexArrays
#define glBindVertexArray hm_glBindVertexArray
#define glEnableVertexAttribArray hm_glEnableVertexAttribArray
#define glVertexAttribPointer hm_glVertexAttribPointer
#define glVertexAttribDivisor hm_glVertexAttribDivisor
#define glCreateShader hm_glCreateShader
#define glDeleteShader hm_glDeleteShader
#define glShaderSource hm_glShaderSource
#define glCompileShader hm_glCompileShader
#define glGetShaderiv hm_glGetShaderiv
#define glGetShaderInfoLog hm_glGetShaderInfoLog
#define glCreateProgram hm_glCreateProgram
#define glDeleteProgram hm_glDeleteProgram
#define glAttachShader hm_glAttachShader
#define glLinkProgram hm_glLinkProgram
#define glGetProgramiv hm_glGetProgramiv
#define glGetProgramInfoLog hm_glGetProgramInfoLog
#define glUseProgram hm_glUseProgram
#define glGetUniformLocation hm_glGetUniformLocation
#define glUniform1i hm_glUniform1i
#define glUniform1f hm_glUniform1f
#define glUniform2f hm_glUniform2f
#define glUniform3f hm_glUniform3f
#define glUniform4f hm_glUniform4f
#define glUniform3fv hm_glUniform3fv
#define glUniform4fv hm_glUniform4fv
#define glUniformMatrix4fv hm_glUniformMatrix4fv

namespace hm::gl {

using ProcLoader = void* (*)(const char* name);

/// Resolves every function in HM_GL_FUNCTIONS. Returns false if any is missing.
bool load(ProcLoader loader);

}  // namespace hm::gl

#endif  // HM_GLES
