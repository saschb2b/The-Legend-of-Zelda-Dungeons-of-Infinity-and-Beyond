#include "system/side_context.h"

#include <SDL.h>
#include <type_traits>

#include "system/window.h"

namespace beyond {

namespace {

constexpr unsigned kEmbedded = 0x30A0;  // the API of OpenGL ES
constexpr int32_t kSurfaceType = 0x3033, kPbuffer = 1, kRenderable = 0x3040, kVersion2 = 4, kRed = 0x3024, kGreen = 0x3023, kBlue = 0x3022;
constexpr int32_t kWidth = 0x3057, kHeight = 0x3056, kVersion = 0x3098, kEnd = 0x3038;

}  // namespace

bool SideContext::Egl::load() {
    bool complete = true;
    const auto find = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(Window::find_function(name));
        complete = complete && function;
    };
#define BEYOND_FIND(name) find(name, "egl" #name)
    BEYOND_FIND(GetCurrentDisplay);
    BEYOND_FIND(QueryAPI);
    BEYOND_FIND(BindAPI);
    BEYOND_FIND(ChooseConfig);
    BEYOND_FIND(CreatePbufferSurface);
    BEYOND_FIND(CreateContext);
    BEYOND_FIND(MakeCurrent);
    BEYOND_FIND(DestroyContext);
    BEYOND_FIND(DestroySurface);
    BEYOND_FIND(ReleaseThread);
#undef BEYOND_FIND
    return complete;
}

// Where the window has its context from somebody else there may be such functions all the same, but no display.
bool SideContext::open() {
    display_ = egl_.load() && egl_.QueryAPI() == kEmbedded ? egl_.GetCurrentDisplay() : nullptr;
    return display_ != nullptr;
}

bool SideContext::open_for_programs() {
#if defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (!open()) return false;
    const auto current = reinterpret_cast<void* (*)()>(Window::find_function("eglGetCurrentContext"));
    shared_ = current ? current() : nullptr;
    return shared_ != nullptr;
#elif defined(_WIN64)
    int profile = 0;
    if (SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile) != 0 || profile != SDL_GL_CONTEXT_PROFILE_ES) return false;
    // Read the handles on the window thread. Never release its context, even for an instant.
    const auto dc = reinterpret_cast<void* (*)()>(Window::find_function("wglGetCurrentDC"));
    const auto current = reinterpret_cast<void* (*)()>(Window::find_function("wglGetCurrentContext"));
    create_ = reinterpret_cast<decltype(create_)>(Window::find_function("wglCreateContextAttribsARB"));
    make_current_ = reinterpret_cast<decltype(make_current_)>(Window::find_function("wglMakeCurrent"));
    destroy_ = reinterpret_cast<decltype(destroy_)>(Window::find_function("wglDeleteContext"));
    display_ = dc ? dc() : nullptr;
    shared_ = current ? current() : nullptr;
    return display_ && shared_ && create_ && make_current_ && destroy_;
#else
    return false;
#endif
}

// The same version as the window asks for: a driver gives the newest one that goes with it, so both get the same.
bool SideContext::enter() {
#if defined(_WIN64)
    if (shared_) {
        // WGL_ARB_create_context and WGL_EXT_create_context_es2_profile. Only offscreen targets are drawn here.
        constexpr int kEs2[] = {0x2091, 2, 0x2092, 0, 0x9126, 4, 0};
        context_ = create_(display_, shared_, kEs2);
        if (context_ && make_current_(display_, context_)) return true;
        if (context_) destroy_(context_);
        context_ = nullptr;
        return false;
    }
#endif
    const int32_t wanted[] = {kSurfaceType, kPbuffer, kRenderable, kVersion2, kRed, 8, kGreen, 8, kBlue, 8, kEnd};
    const int32_t size[] = {kWidth, 1, kHeight, 1, kEnd}, version[] = {kVersion, 2, kEnd};
    void* config = nullptr;
    int32_t count = 0;
    if (!display_ || !egl_.BindAPI(kEmbedded) || !egl_.ChooseConfig(display_, wanted, &config, 1, &count) || count == 0) return false;
    surface_ = egl_.CreatePbufferSurface(display_, config, size);
    context_ = egl_.CreateContext(display_, config, shared_, version);
    if (surface_ && context_ && egl_.MakeCurrent(display_, surface_, surface_, context_)) return true;
    leave();
    return false;
}

void SideContext::leave() {
    if (!display_) return;
#if defined(_WIN64)
    if (shared_) {
        make_current_(nullptr, nullptr);
        destroy_(context_);
        shared_ = display_ = context_ = nullptr;
        return;
    }
#endif
    egl_.MakeCurrent(display_, nullptr, nullptr, nullptr);
    if (context_) egl_.DestroyContext(display_, context_);
    if (surface_) egl_.DestroySurface(display_, surface_);
    egl_.ReleaseThread();
    shared_ = display_ = surface_ = context_ = nullptr;
}

}  // namespace beyond
