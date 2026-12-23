// For tests of draw/: an OpenGL ES 2 context without a window, drawn by Mesa's software renderer, with a small picture in
// place of the window. It counts the calls of every OpenGL function.
#pragma once

#include <dlfcn.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include "draw/gl.h"

namespace test {

inline std::map<std::string, int> calls;  // how often each function was called. The counters keep pointers into it
inline bool draw_nothing = false;         // leaves out the calls that draw, to measure the time of everything else
inline PFNEGLGETPROCADDRESSPROC find_function = nullptr;
inline EGLDisplay display = nullptr;

template <int number, typename Pointer>
struct Counted;
template <int number, typename Result, typename... Arguments>
struct Counted<number, Result (*)(Arguments...)> {
    static inline Result (*real)(Arguments...) = nullptr;
    static inline int* count = nullptr;
    static inline bool draws = false;
    static Result call(Arguments... arguments) {
        ++*count;
        if (draws && draw_nothing) return Result();
        return real(arguments...);
    }
};

// Finds a function and puts a counter before it.
inline void* find(const char* name) {
    void* found = reinterpret_cast<void*>(find_function(name));
    if (!found) return nullptr;
#define BEYOND_GL_COUNT(result, function, arguments) \
    if (std::strcmp(name, "gl" #function) == 0) { \
        using Counter = Counted<__COUNTER__, result(*) arguments>; \
        Counter::real = reinterpret_cast<result(*) arguments>(found); \
        Counter::count = &calls[#function]; \
        Counter::draws = std::strncmp(#function, "Draw", 4) == 0 || std::strcmp(#function, "Clear") == 0; \
        return reinterpret_cast<void*>(&Counter::call); \
    }
    BEYOND_GL_FUNCTIONS(BEYOND_GL_COUNT)
#undef BEYOND_GL_COUNT
    return found;
}

inline void forget_calls() {
    for (auto& [name, count] : calls) count = 0;
}

inline int total_calls() {
    int total = 0;
    for (const auto& [name, count] : calls) total += count;
    return total;
}

// Makes the context current. False with a line on the error output if this computer cannot. `normal` asks for a normal OpenGL, which
// can count pixels. Without `software` this computer's graphics processor draws.
inline bool open_context(int width, int height, bool normal = false, bool software = true) {
    if (software) setenv("LIBGL_ALWAYS_SOFTWARE", "1", 1);
    setenv("EGL_PLATFORM", "surfaceless", 1);
    void* library = dlopen("libEGL.so.1", RTLD_NOW);
    if (!library) return std::fprintf(stderr, "no libEGL\n"), false;
    find_function = reinterpret_cast<PFNEGLGETPROCADDRESSPROC>(dlsym(library, "eglGetProcAddress"));
#define FIND_EGL(name) const auto name##_ = reinterpret_cast<decltype(&name)>(dlsym(library, #name))
    FIND_EGL(eglInitialize);
    FIND_EGL(eglBindAPI);
    FIND_EGL(eglChooseConfig);
    FIND_EGL(eglCreatePbufferSurface);
    FIND_EGL(eglCreateContext);
    FIND_EGL(eglMakeCurrent);
#undef FIND_EGL
    const auto get_display = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(find_function("eglGetPlatformDisplayEXT"));
    display = get_display ? get_display(EGL_PLATFORM_SURFACELESS_MESA, nullptr, nullptr) : EGL_NO_DISPLAY;
    if (!display || !eglInitialize_(display, nullptr, nullptr) || !eglBindAPI_(normal ? EGL_OPENGL_API : EGL_OPENGL_ES_API)) {
        return std::fprintf(stderr, "no EGL without a window\n"), false;
    }
    const EGLint wanted[] = {EGL_RENDERABLE_TYPE, normal ? EGL_OPENGL_BIT : EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RED_SIZE, 8,
                             EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint count = 0;
    if (!eglChooseConfig_(display, wanted, &config, 1, &count) || count == 0) return std::fprintf(stderr, "no EGL config\n"), false;
    const EGLint size[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    const EGLSurface window = eglCreatePbufferSurface_(display, config, size);
    const EGLContext context = eglCreateContext_(display, config, EGL_NO_CONTEXT, normal ? nullptr : version);
    if (!context || !eglMakeCurrent_(display, window, window, context)) return std::fprintf(stderr, "no OpenGL ES 2\n"), false;
    return true;
}

inline void close_context() {
    void* library = dlopen("libEGL.so.1", RTLD_NOW);
    reinterpret_cast<decltype(&eglMakeCurrent)>(dlsym(library, "eglMakeCurrent"))(display, nullptr, nullptr, nullptr);
    reinterpret_cast<decltype(&eglTerminate)>(dlsym(library, "eglTerminate"))(display);
    reinterpret_cast<decltype(&eglReleaseThread)>(dlsym(library, "eglReleaseThread"))();
}

}  // namespace test
