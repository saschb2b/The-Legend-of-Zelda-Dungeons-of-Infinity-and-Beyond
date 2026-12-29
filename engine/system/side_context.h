// A second OpenGL context for a thread that gets something ready while the window goes on in its own. Normally it shares nothing with that one, because shared
// textures and programs are where the drivers of phones fail. What such a thread hands over are plain bytes.
//
// open() needs EGL and OpenGL ES. On Windows open_for_programs() uses WGL with the same profile as the window.
//
//   if (!context.open()) …          in the thread of the window
//   if (context.enter()) …          in the other one, which has it from then on
//   context.leave();                there as well. Nothing is left of it then
#pragma once

#include <cstdint>

namespace beyond {

class SideContext {
public:
    bool open();
    // Only on desktops. The title hands over linked programs, and no context uses them before the other is through.
    bool open_for_programs();
    bool enter();
    void leave();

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

#if defined(_WIN64)
    // The Windows packages are 64 bit. WGL uses the same calling convention there as the rest of the program.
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
