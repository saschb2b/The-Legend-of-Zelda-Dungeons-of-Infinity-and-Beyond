#include "system/echoes.h"

#include <SDL.h>

#include <algorithm>

namespace beyond {

bool Echoes::take(const SDL_Event& event, bool types, bool points) {
    switch (event.type) {
        case SDL_KEYDOWN: return event.key.repeat ? goes_on(event.key.keysym.scancode) : begin(event.key.keysym.scancode, types);
        case SDL_KEYUP: return end(event.key.keysym.scancode);
        case SDL_TEXTINPUT: return types;
        case SDL_MOUSEBUTTONDOWN: return begin(-event.button.button, types || points);
        case SDL_MOUSEBUTTONUP: return end(-event.button.button);
        case SDL_MOUSEMOTION:
        case SDL_MOUSEWHEEL: return types || points;
        default: return false;
    }
}

bool Echoes::begin(int what, bool is_echo) {
    end(what);
    if (is_echo) held_.push_back(what);
    return is_echo;
}

bool Echoes::end(int what) {
    const auto found = std::find(held_.begin(), held_.end(), what);
    if (found == held_.end()) return false;
    held_.erase(found);
    return true;
}

bool Echoes::goes_on(int what) const { return std::find(held_.begin(), held_.end(), what) != held_.end(); }

}  // namespace beyond
