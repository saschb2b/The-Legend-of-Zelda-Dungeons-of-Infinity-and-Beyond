// A handheld with its own displays supplies these three functions. It owns the surface for the lifetime of the window.
#pragma once

struct SDL_Surface;

namespace beyond {

SDL_Surface* flat_surface(int& width, int& height);
void present_flat_surface(SDL_Surface* screen);
void close_flat_surface(SDL_Surface* screen);

}  // namespace beyond
