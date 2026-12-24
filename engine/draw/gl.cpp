#include "draw/gl.h"

#include <cstring>

namespace beyond {

const char* OpenGL::load(Find find) {
#define BEYOND_GL_LOAD(result, name, arguments) \
    name = reinterpret_cast<result(BEYOND_GL_CALL*) arguments>(find("gl" #name)); \
    if (!name) return "gl" #name;
    BEYOND_GL_FUNCTIONS(BEYOND_GL_LOAD)
#undef BEYOND_GL_LOAD
    const char* const more = reinterpret_cast<const char*>(GetString(gl::kExtensions));
    on_the_side = more && std::strstr(more, "parallel_shader_compile");
    if (more && std::strstr(more, "OES_get_program_binary")) {
        int formats = 0;
        GetIntegerv(gl::kProgramFormats, &formats);
        if (formats > 0) GetProgramBinary = reinterpret_cast<decltype(GetProgramBinary)>(find("glGetProgramBinaryOES"));
        if (GetProgramBinary) ProgramBinary = reinterpret_cast<decltype(ProgramBinary)>(find("glProgramBinaryOES"));
    }
    return nullptr;
}

}  // namespace beyond
