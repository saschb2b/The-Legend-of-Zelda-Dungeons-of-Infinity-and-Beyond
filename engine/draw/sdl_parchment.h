// The map shaders on New 3DS. All three passes draw into the game's own cached surfaces.
#pragma once

#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
#include <SDL.h>

#include <array>

namespace beyond::parchment {

using Uniform = std::array<float, 4>;
void paper(SDL_Renderer* renderer, SDL_Rect page, const Uniform& sheet, const Uniform& look, const Uniform& light, const Uniform& paint);
void sort(SDL_Renderer* renderer, SDL_Texture* source);
void ink(SDL_Renderer* renderer, SDL_Texture* source, SDL_Rect page, SDL_FRect part, const Uniform& plan, const Uniform& ground,
         const Uniform& wall, const Uniform& line);

}  // namespace beyond::parchment
#endif
