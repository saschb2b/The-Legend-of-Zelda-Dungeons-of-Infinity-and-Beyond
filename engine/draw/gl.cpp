#include "draw/gl.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace beyond {

namespace {

// Only the version of a normal OpenGL begins with its number, that of an ES with a name.
bool is_normal(const char* version) { return version && *version >= '0' && *version <= '9'; }

bool wants_old_shaders() {
    const char* const wanted = std::getenv("BEYOND_OPENGL");
    return wanted && std::string_view(wanted) == "old";
}

// What the graphics chip calls itself. BEYOND_CHIP stands for another name, so that every test and every picture can go that chip's way on any computer.
const char* name_of_chip(const char* its_own) {
    const char* const wanted = std::getenv("BEYOND_CHIP");
    return wanted ? wanted : its_own;
}

}  // namespace

const char* OpenGL::load(Find find) {
#define BEYOND_GL_LOAD(result, name, arguments) \
    name = reinterpret_cast<result(BEYOND_GL_CALL*) arguments>(find("gl" #name)); \
    if (!name) return "gl" #name;
    BEYOND_GL_FUNCTIONS(BEYOND_GL_LOAD)
#undef BEYOND_GL_LOAD
    const char* const more = reinterpret_cast<const char*>(GetString(gl::kExtensions));
    const char* const version = reinterpret_cast<const char*>(GetString(gl::kVersion));
    // The context before may have been of the other kind (Window::make_context).
    takes_es_shaders = is_es = true;
    GetProgramBinary = nullptr;
    ProgramBinary = nullptr;
    keeps_most = is_normal(version) || (version && std::strstr(version, "OpenGL ES 3")) || (more && std::strstr(more, "EXT_blend_minmax"));
    if (is_normal(version)) {
        takes_es_shaders = more && std::strstr(more, "GL_ARB_ES2_compatibility") && !wants_old_shaders();
        is_es = false;
    }
    const char* const maker = reinterpret_cast<const char*>(GetString(gl::kVendor));
    is_nouveau = maker && std::string_view(maker) == "nouveau";
    const char* const chip = name_of_chip(reinterpret_cast<const char*>(GetString(gl::kRenderer)));
    mixes_uniforms = chip && std::strstr(chip, "Adreno (TM) 7");
    const auto offers = [list = std::string_view(more ? more : "")](std::string_view name) {
        for (size_t at = list.find(name); at != list.npos; at = list.find(name, at + name.size())) {
            const size_t end = at + name.size();
            if ((at == 0 || list[at - 1] == ' ') && (end == list.size() || list[end] == ' ')) return true;
        }
        return false;
    };
    on_the_side = offers("GL_KHR_parallel_shader_compile") || offers("GL_ARB_parallel_shader_compile");
    if (more && std::strstr(more, "OES_get_program_binary")) {
        int formats = 0;
        GetIntegerv(gl::kProgramFormats, &formats);
        if (formats > 0) GetProgramBinary = reinterpret_cast<decltype(GetProgramBinary)>(find("glGetProgramBinaryOES"));
        if (GetProgramBinary) ProgramBinary = reinterpret_cast<decltype(ProgramBinary)>(find("glProgramBinaryOES"));
    }
    if (!GetProgramBinary && !is_es && more && std::strstr(more, "GL_ARB_get_program_binary")) {
        int formats = 0;
        GetIntegerv(gl::kProgramFormats, &formats);
        if (formats > 0) GetProgramBinary = reinterpret_cast<decltype(GetProgramBinary)>(find("glGetProgramBinary"));
        if (GetProgramBinary) ProgramBinary = reinterpret_cast<decltype(ProgramBinary)>(find("glProgramBinary"));
    }
    return nullptr;
}

void OpenGL::read(int x, int y, int width, int height, uint8_t* rgba) const {
    const int alone = is_nouveau && height > 1 ? 1 : 0;
    if (alone) ReadPixels(x, y, width, alone, gl::kRgba, gl::kByte, rgba);
    ReadPixels(x, y + alone, width, height - alone, gl::kRgba, gl::kByte, rgba + 4 * static_cast<ptrdiff_t>(alone) * width);
}

// OpenGL only gives them with 32 bits for each number, so it goes in parts.
void OpenGL::read_bright(int x, int y, int width, int height, uint8_t* rgba) const {
    constexpr int kRows = 64;
    std::vector<float> numbers(4 * static_cast<size_t>(width) * static_cast<size_t>(std::min(kRows, height)));
    for (int row = 0; row < height; row += kRows) {
        const int rows = std::min(kRows, height - row);
        ReadPixels(x, y + row, width, rows, gl::kRgba, gl::kFloat, numbers.data());
        const size_t count = 4 * static_cast<size_t>(width) * static_cast<size_t>(rows);
        for (size_t i = 0; i < count; i++) *rgba++ = static_cast<uint8_t>(numbers[i] > 0 ? std::min(numbers[i], 1.0f) * 255 + 0.5f : 0.0f);
    }
}

}  // namespace beyond
