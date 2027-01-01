// The same Graphics commands and SDL textures, submitted in batches to the top screen on New 3DS.
#pragma once

#include <SDL.h>

namespace beyond::ctr {

void open_room(SDL_Surface* pixels);
void begin_room(unsigned name);
struct Lens {
    int left = 0, top = 0;
    float scale = 1, step = 0;
    const uint32_t (*lights)[64] = nullptr;
    uint32_t haze[224]{};
    int serial = -1;
    float camera_x = 0, camera_y = 0;
    int window_top = 0, window_bottom = 0;
    const void* owner = nullptr;
    void (*windows)(const void*, int, uint32_t*) = nullptr;
    int margin = 0;
    const uint32_t (*left_lights)[16] = nullptr;
    const uint32_t (*right_lights)[16] = nullptr;
};
bool project_room(const Lens& lens);
bool clear(unsigned target, SDL_Texture* image, uint32_t ink);
bool draw(unsigned target, SDL_Texture* image, SDL_Renderer* renderer, SDL_Texture* source, const SDL_Vertex* vertices,
          unsigned count, const SDL_Rect& clip, SDL_BlendMode blend, bool smooth, bool mask = false);
void changed(SDL_Texture* image, int first, int height);
void discard(SDL_Texture* image);
void resolve(unsigned target, SDL_Texture* image);
bool present_room();
void close_room();

}  // namespace beyond::ctr
