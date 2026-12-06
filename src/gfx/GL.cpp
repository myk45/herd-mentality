#include "gfx/GL.h"

#if !defined(HM_GLES)

#include "core/Log.h"

#define HM_GL_DEFINE(type, name) type hm_##name = nullptr;
HM_GL_FUNCTIONS(HM_GL_DEFINE)
#undef HM_GL_DEFINE

namespace hm::gl {

bool load(ProcLoader loader) {
    bool ok = true;
#define HM_GL_LOAD(type, name)                                     \
    hm_##name = reinterpret_cast<type>(loader(#name));             \
    if (!hm_##name) {                                              \
        log::error("missing OpenGL function {}", #name);           \
        ok = false;                                                \
    }
    HM_GL_FUNCTIONS(HM_GL_LOAD)
#undef HM_GL_LOAD
    return ok;
}

}  // namespace hm::gl

#endif  // !HM_GLES
