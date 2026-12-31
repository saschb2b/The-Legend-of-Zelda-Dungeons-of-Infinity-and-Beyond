// The same path on the PC as on a handheld, including a trip through a surface.
#if defined(BEYOND_SDL_FLAT)
#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "draw/graphics.h"

namespace {
SDL_Renderer* renderer;
void* find(const char* name) { return std::strcmp(name, "SDL_Renderer") == 0 ? renderer : nullptr; }
}

int main() {
    using namespace beyond;
    SDL_Surface* screen = SDL_CreateRGBSurfaceWithFormat(0, 960, 544, 32, SDL_PIXELFORMAT_RGBA32);
    renderer = SDL_CreateSoftwareRenderer(screen);
    Graphics graphics;
    std::string error;
    if (!renderer || !graphics.start(find, error)) {
        std::fprintf(stderr, "%s %s\n", error.c_str(), SDL_GetError());
        return 1;
    }
    graphics.set_window(960, 544);
    const int surface = graphics.add_surface(16, 16);
    if (!graphics.set_target(surface)) return 2;
    const auto rectangle = [&](int texture, uint32_t colour, float left, float top) {
        const Vertex points[] = {{left, top, colour, 0, 0}, {left + 16, top, colour, 1, 0},
                                 {left + 16, top + 16, colour, 1, 1}, {left, top + 16, colour, 0, 1}};
        std::copy_n(points, 4, graphics.quads(1, texture));
    };
    const int red = graphics.add_texture({1, 1, {227, 41, 28, 255}});
    rectangle(red, 0xffffffff, 0, -8);
    rectangle(0, 0xff1166dd, 0, 8);
    graphics.reset_target();
    rectangle(surface, 0xffffffff, 64, 128);
    graphics.end_picture();
    unsigned char pixels[4 * 16 * 16] = {};
    graphics.read(0, {64, 128, 16, 16}, pixels);
    const auto right = [](const unsigned char* sample, int r, int g, int b) {
        return sample[0] == r && sample[1] == g && sample[2] == b;
    };
    const bool good = right(pixels + 4 * (4 * 16 + 4), 227, 41, 28) && right(pixels + 4 * (12 * 16 + 4), 221, 102, 17);
    graphics.stop();
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(screen);
    return good ? 0 : 3;
}
#else
int main() { return 0; }
#endif
