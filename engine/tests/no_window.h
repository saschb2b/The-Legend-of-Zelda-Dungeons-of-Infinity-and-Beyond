// For tests that open windows.
#pragma once

#include <SDL.h>

namespace beyond {

// Whatever the caller says, nothing may appear: SDL draws into memory. That needs EGL, which Windows and macOS lack. There only
// WindowSettings::hidden helps.
inline void show_nothing() {
#if defined(_WIN32) || defined(__APPLE__)
    SDL_setenv("SDL_VIDEODRIVER", "", 1);
#else
    SDL_setenv("SDL_VIDEODRIVER", "offscreen", 1);
#endif
}

}  // namespace beyond
