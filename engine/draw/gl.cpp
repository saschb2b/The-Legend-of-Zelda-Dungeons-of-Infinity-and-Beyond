#include "draw/gl.h"

#include <cstdlib>
#include <cstring>
#include <string_view>

namespace beyond {

namespace {

// Only the version of a normal OpenGL begins with its number, that of an ES with a name.
bool is_normal(const char* version) { return version && *version >= '0' && *version <= '9'; }

bool wants_old_shaders() {
    const char* const wanted = std::getenv("BEYOND_OPENGL");
    return wanted && std::string_view(wanted) == "old";
}

}  // namespace

const char* OpenGL::load(Find find) {
#define BEYOND_GL_LOAD(result, name, arguments) \
    name = reinterpret_cast<result(BEYOND_GL_CALL*) arguments>(find("gl" #name)); \
    if (!name) return "gl" #name;
    BEYOND_GL_FUNCTIONS(BEYOND_GL_LOAD)
#undef BEYOND_GL_LOAD
    const char* const more = reinterpret_cast<const char*>(GetString(gl::kExtensions));
    if (is_normal(reinterpret_cast<const char*>(GetString(gl::kVersion)))) {
        takes_es_shaders = more && std::strstr(more, "GL_ARB_ES2_compatibility") && !wants_old_shaders();
    }
    const char* const maker = reinterpret_cast<const char*>(GetString(gl::kVendor));
    is_nouveau = maker && std::string_view(maker) == "nouveau";
    on_the_side = more && std::strstr(more, "parallel_shader_compile");
    if (more && std::strstr(more, "OES_get_program_binary")) {
        int formats = 0;
        GetIntegerv(gl::kProgramFormats, &formats);
        if (formats > 0) GetProgramBinary = reinterpret_cast<decltype(GetProgramBinary)>(find("glGetProgramBinaryOES"));
        if (GetProgramBinary) ProgramBinary = reinterpret_cast<decltype(ProgramBinary)>(find("glProgramBinaryOES"));
    }
    return nullptr;
}

void OpenGL::read(int x, int y, int width, int height, uint8_t* rgba) const {
    const int alone = is_nouveau && height > 1 ? 1 : 0;
    if (alone) ReadPixels(x, y, width, alone, gl::kRgba, gl::kByte, rgba);
    ReadPixels(x, y + alone, width, height - alone, gl::kRgba, gl::kByte, rgba + 4 * static_cast<ptrdiff_t>(alone) * width);
}

}  // namespace beyond
