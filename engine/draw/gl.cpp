#include "draw/gl.h"

namespace beyond {

const char* OpenGL::load(Find find) {
#define BEYOND_GL_LOAD(result, name, arguments) \
    name = reinterpret_cast<result(BEYOND_GL_CALL*) arguments>(find("gl" #name)); \
    if (!name) return "gl" #name;
    BEYOND_GL_FUNCTIONS(BEYOND_GL_LOAD)
#undef BEYOND_GL_LOAD
    return nullptr;
}

}  // namespace beyond
