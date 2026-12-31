#if defined(__vita__)

#include "system/vita.h"

#include <SDL.h>
#include <psp2/kernel/threadmgr/callback.h>
#include <psp2/power.h>

extern "C" {
unsigned int _newlib_heap_size_user = beyond::kVitaHeapMiB * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 2 * 1024 * 1024;
}

namespace beyond {

namespace {

SceUID callback = -1;
bool away = false;

void background(bool now) {
    if (now == away) return;
    SDL_Event event{};
    event.type = now ? SDL_APP_WILLENTERBACKGROUND : SDL_APP_DIDENTERFOREGROUND;
    if (SDL_PushEvent(&event) == 1) away = now;
}

// Runs on the same thread that calls sceKernelCheckCallback. The window and the sound device already watch these events.
int power(int, int, int what, void*) {
    if (what & (SCE_POWER_CB_SYSTEM_SUSPEND | SCE_POWER_CB_APP_SUSPEND)) background(true);
    if (what & (SCE_POWER_CB_SYSTEM_RESUME | SCE_POWER_CB_APP_RESUME)) background(false);
    return 0;
}

}  // namespace

void begin_vita() {
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "VITA gxm");
    callback = sceKernelCreateCallback("Beyond power", 0, power, nullptr);
    if (callback >= 0 && scePowerRegisterCallback(callback) < 0) {
        sceKernelDeleteCallback(callback);
        callback = -1;
    }
}

void vita_events() {
    if (callback >= 0) sceKernelCheckCallback();
}

void end_vita() {
    if (callback < 0) return;
    scePowerUnregisterCallback(callback);
    sceKernelDeleteCallback(callback);
    callback = -1;
}

}  // namespace beyond
#endif
