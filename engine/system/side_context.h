// A second OpenGL context for a thread that gets something ready while the window goes on in its own. Normally it shares nothing with that one, because shared
// textures and programs are where the drivers of phones fail. What such a thread hands over are plain bytes.
//
// open() needs EGL and OpenGL ES. On Windows open_for_driver() uses WGL with the same profile as the window.
//
//   if (!context.open()) …          in the thread of the window
//   if (context.enter()) …          in the other one, which has it from then on
//   context.leave();                there as well. Nothing is left of it then
#pragma once

#include <cstdint>

namespace beyond {

class SideContext {
public:
    SideContext() = default;
    ~SideContext();
    SideContext(const SideContext&) = delete;
    SideContext& operator=(const SideContext&) = delete;

    bool open();
    bool open_for_programs();  // shared programs on Linux with EGL
    bool open_for_driver();    // only the driver remembers what was made, no shared objects
    bool enter();
    void leave();
    bool ended() const;  // after leave(): also through the driver's thread detach on Windows
    void answer() const;  // broadcasts to the hidden window, on the thread that made it

private:
    // The part of EGL 1.4 that it takes. Numbers and names are those of its specification.
    struct Egl {
        void* (*GetCurrentDisplay)() = nullptr;
        unsigned (*QueryAPI)() = nullptr;
        unsigned (*BindAPI)(unsigned api) = nullptr;
        unsigned (*ChooseConfig)(void* display, const int32_t* wanted, void** configs, int32_t most, int32_t* count) = nullptr;
        void* (*CreatePbufferSurface)(void* display, void* config, const int32_t* wanted) = nullptr;
        void* (*CreateContext)(void* display, void* config, void* shared, const int32_t* wanted) = nullptr;
        unsigned (*MakeCurrent)(void* display, void* draws, void* reads, void* context) = nullptr;
        unsigned (*DestroyContext)(void* display, void* context) = nullptr;
        unsigned (*DestroySurface)(void* display, void* surface) = nullptr;
        unsigned (*ReleaseThread)() = nullptr;
        bool load();
    };

#if defined(_WIN64) && !defined(BEYOND_XBOX)
    // The Windows packages are 64 bit. WGL uses the same calling convention there as the rest of the program.
    bool enter_window();
    bool embedded_ = false;
    int format_ = 0;
    void* ordinary_ = nullptr;
    void* thread_ = nullptr;  // owned until the window thread has joined us
    void* (*first_)(void*) = nullptr;
    void* (*create_)(void*, void*, const int*) = nullptr;
    int (*make_current_)(void*, void*) = nullptr;
    int (*destroy_)(void*) = nullptr;
#endif
    Egl egl_;
    void* shared_ = nullptr;
    void* display_ = nullptr;
    void* surface_ = nullptr;
    void* context_ = nullptr;
};

}  // namespace beyond
