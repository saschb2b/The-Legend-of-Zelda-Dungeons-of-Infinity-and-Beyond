// An OpenGL that takes everything and draws nothing. With it the whole engine runs in a test that has no display, no graphics
// driver and no time to wait for one: everything happens, but nobody sees it. All pixels that are read back are white. So a mask
// that the game makes out of a surface is full, as it nearly always is in the game.
//
//     drawing.start(game, blind::find, error, false);
#pragma once

#include <cstring>

#include "draw/gl.h"

namespace beyond::blind {

#define BEYOND_GL_NOTHING(result, name, arguments) \
    inline result BEYOND_GL_CALL name arguments { return result(); }
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
BEYOND_GL_FUNCTIONS(BEYOND_GL_NOTHING)
#pragma GCC diagnostic pop
#undef BEYOND_GL_NOTHING

inline uint32_t last_number = 0;

inline void BEYOND_GL_CALL give_numbers(int count, uint32_t* numbers) {
    for (int n = 0; n < count; n++) numbers[n] = ++last_number;
}
inline uint32_t BEYOND_GL_CALL make_program() { return ++last_number; }
inline uint32_t BEYOND_GL_CALL make_shader(uint32_t) { return ++last_number; }
inline uint32_t BEYOND_GL_CALL is_complete(uint32_t) { return gl::kFramebufferComplete; }
inline void BEYOND_GL_CALL get(uint32_t what, int* value) { *value = what == gl::kMaxTextureSize ? 4096 : 0; }
inline void BEYOND_GL_CALL get_of(uint32_t, uint32_t what, int* value) { *value = what == gl::kActiveUniforms ? 0 : 1; }
inline void BEYOND_GL_CALL read_pixels(int, int, int width, int height, uint32_t, uint32_t, void* pixels) {
    std::memset(pixels, 255, static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
}

inline void* find(const char* name) {
    const auto is = [&](const char* other) { return std::strcmp(name, other) == 0; };
    if (is("glGenBuffers") || is("glGenFramebuffers") || is("glGenTextures")) return reinterpret_cast<void*>(give_numbers);
    if (is("glCreateProgram")) return reinterpret_cast<void*>(make_program);
    if (is("glCreateShader")) return reinterpret_cast<void*>(make_shader);
    if (is("glCheckFramebufferStatus")) return reinterpret_cast<void*>(is_complete);
    if (is("glGetIntegerv")) return reinterpret_cast<void*>(get);
    if (is("glGetProgramiv") || is("glGetShaderiv")) return reinterpret_cast<void*>(get_of);
    if (is("glReadPixels")) return reinterpret_cast<void*>(read_pixels);
#define BEYOND_GL_FIND(result, function, arguments) \
    if (is("gl" #function)) return reinterpret_cast<void*>(function);
    BEYOND_GL_FUNCTIONS(BEYOND_GL_FIND)
#undef BEYOND_GL_FIND
    return nullptr;
}

}  // namespace beyond::blind
