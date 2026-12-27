// The events that a test sends, as if SDL had seen them.
#pragma once

#include <SDL.h>

namespace beyond {

// Nothing is in it but its type. An SDL_Event is a union, and of one {} only has to empty the first member: the rest may hold a key like Alt, for example.
inline SDL_Event make_event(Uint32 type) {
    SDL_Event event;
    SDL_zero(event);
    event.type = type;
    return event;
}

}  // namespace beyond
