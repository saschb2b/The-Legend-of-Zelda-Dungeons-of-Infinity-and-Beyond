// SDL 2.32 on 3DS creates its playback thread on the system processor if allowed.
// Keep SDL's audio callback, priority, queue, DSP sleep hooks and join. Just choose the
// application processor on the New 3DS. No other thread, including the DSP's, moves.
#include "audio.h"

#include <3ds.h>
#include <SDL.h>

#include <cstring>

namespace {
thread_local bool playback = false;
}

extern "C" {
int __real_SDL_SYS_CreateThread(SDL_Thread* thread);
Thread __real_threadCreate(ThreadFunc entry, void* data, size_t stack, int priority, int core, bool detached);

int __wrap_SDL_SYS_CreateThread(SDL_Thread* thread) {
    const char* name = SDL_GetThreadName(thread);
    playback = name && std::strncmp(name, "SDLAudioP", 9) == 0;
    const int result = __real_SDL_SYS_CreateThread(thread);
    playback = false;
    return result;
}

Thread __wrap_threadCreate(ThreadFunc entry, void* data, size_t stack, int priority, int core, bool detached) {
    return beyond::ctr::start_thread(playback, core, [&](int cpu) {
        return __real_threadCreate(entry, data, stack, priority, cpu, detached);
    });
}
}
