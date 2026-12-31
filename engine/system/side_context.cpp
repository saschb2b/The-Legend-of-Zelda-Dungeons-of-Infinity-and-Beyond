#include "system/side_context.h"

#include <SDL.h>
#include <type_traits>
#if defined(_WIN64) && !defined(BEYOND_XBOX)
#include <windows.h>
#endif

#include "system/window.h"

namespace beyond {

namespace {

constexpr unsigned kEmbedded = 0x30A0;  // the API of OpenGL ES
constexpr int32_t kSurfaceType = 0x3033, kPbuffer = 1, kRenderable = 0x3040, kVersion2 = 4, kRed = 0x3024, kGreen = 0x3023, kBlue = 0x3022;
constexpr int32_t kWidth = 0x3057, kHeight = 0x3056, kVersion = 0x3098, kEnd = 0x3038;

}  // namespace

SideContext::~SideContext() {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    if (thread_) CloseHandle(thread_);
#endif
}

bool SideContext::ended() const {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    if (thread_) return WaitForSingleObject(thread_, 0) == WAIT_OBJECT_0;
#endif
    return true;
}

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
#if defined(BEYOND_XBOX)
    return false;
#else
    display_ = egl_.load() && egl_.QueryAPI() == kEmbedded ? egl_.GetCurrentDisplay() : nullptr;
    return display_ != nullptr;
#endif
}

bool SideContext::open_for_programs() {
#if defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (!open()) return false;
    const auto current = reinterpret_cast<void* (*)()>(Window::find_function("eglGetCurrentContext"));
    shared_ = current ? current() : nullptr;
    return shared_ != nullptr;
#else
    return false;
#endif
}

bool SideContext::open_for_driver() {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    // Keep only the format and the API. Neither the window nor its context goes to the thread.
    int profile = 0;
    if (SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile) != 0) return false;
    embedded_ = profile == SDL_GL_CONTEXT_PROFILE_ES;
    const auto dc = reinterpret_cast<HDC (*)()>(Window::find_function("wglGetCurrentDC"));
    format_ = dc ? GetPixelFormat(dc()) : 0;
    first_ = reinterpret_cast<decltype(first_)>(Window::find_function("wglCreateContext"));
    create_ = reinterpret_cast<decltype(create_)>(Window::find_function("wglCreateContextAttribsARB"));
    make_current_ = reinterpret_cast<decltype(make_current_)>(Window::find_function("wglMakeCurrent"));
    destroy_ = reinterpret_cast<decltype(destroy_)>(Window::find_function("wglDeleteContext"));
    return format_ && first_ && (!embedded_ || create_) && make_current_ && destroy_;
#else
    return open();
#endif
}

#if defined(_WIN64) && !defined(BEYOND_XBOX)
// A hidden window of our own. On Radeon sharing even one program with the visible window stops it during a link or the first draw.
// The driver recognises our ES shaders later only if an ordinary context was current here first, as in SDL's window.
bool SideContext::enter_window() {
    // Keep a handle while the thread still owns its ID. A driver DLL can also hang when Windows detaches it at thread exit.
    thread_ = OpenThread(SYNCHRONIZE, FALSE, GetCurrentThreadId());
    if (!thread_) return false;
    WNDCLASSW type{};
    type.style = CS_OWNDC;
    type.lpfnWndProc = DefWindowProcW;
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = L"BeyondShaderWindow";
    if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
    const HWND window = CreateWindowExW(0, type.lpszClassName, L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, type.hInstance, nullptr);
    if (!window) return false;
    surface_ = window;
    const HDC dc = GetDC(window);
    display_ = dc;
    PIXELFORMATDESCRIPTOR descriptor{};
    if (!dc || !DescribePixelFormat(dc, format_, sizeof descriptor, &descriptor) || !SetPixelFormat(dc, format_, &descriptor)) return false;
    context_ = first_(dc);
    if (!context_ || !make_current_(dc, context_)) return false;
    if (!embedded_) return true;
    constexpr int kEs2[] = {0x2091, 2, 0x2092, 0, 0x9126, 4, 0};  // WGL_EXT_create_context_es2_profile
    ordinary_ = context_;
    context_ = create_(dc, nullptr, kEs2);
    return context_ && make_current_(dc, context_);
}
#endif

// The same version as the window asks for: a driver gives the newest one that goes with it, so both get the same.
bool SideContext::enter() {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    if (format_) {
        if (enter_window()) return true;
        leave();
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

// Even a window that nobody sees receives changes to the display and controllers. The sender can be waiting for our answer.
void SideContext::answer() const {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    MSG message;
    while (PeekMessageW(&message, static_cast<HWND>(surface_), 0, 0, PM_REMOVE)) DispatchMessageW(&message);
#endif
}

void SideContext::leave() {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    if (format_) {
        make_current_(nullptr, nullptr);
        if (context_) destroy_(context_);
        if (ordinary_) destroy_(ordinary_);
        const HWND window = static_cast<HWND>(surface_);
        if (display_) ReleaseDC(window, static_cast<HDC>(display_));
        if (window) DestroyWindow(window);
        ordinary_ = display_ = surface_ = context_ = nullptr;
        return;
    }
#endif
    if (!display_) return;
    egl_.MakeCurrent(display_, nullptr, nullptr, nullptr);
    if (context_) egl_.DestroyContext(display_, context_);
    if (surface_) egl_.DestroySurface(display_, surface_);
    egl_.ReleaseThread();
    shared_ = display_ = surface_ = context_ = nullptr;
}

}  // namespace beyond
