// The same 400 by 240 software target as the handheld. No LCD swap, sleep events or vblank on the test host.
#include "system/flat_surface.h"
#include "../../platforms/3ds/panel.h"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>

namespace beyond {

namespace {
ctr::Panel bottom;
}

SDL_Surface* flat_surface(int& width, int& height) {
    width = ctr::kTop;
    height = ctr::kHeight;
    return SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
}

void close_flat_surface(SDL_Surface* target) { SDL_FreeSurface(target); }
void present_flat_surface(SDL_Surface*) {}
ctr::Panel& ctr::companion_pixels() { return bottom; }
void ctr::show_companion() {
    uint32_t sum = 0;
    for (const auto pixel : bottom) sum = sum * 31 + pixel;
    std::printf("3DS companion %08x\n", sum);
    if (const char* path = std::getenv("BEYOND_TEST_LCD")) {
        FILE* output = std::fopen(path, "ab");
        if (!output) std::abort();
        const auto written = std::fwrite(bottom.data(), sizeof(bottom), 1, output);
        if (std::fclose(output) || written != 1) std::abort();
    }
}
void ctr::show_panel(const Explored& map, Status status) {
    draw_panel(bottom, map, status);
    uint32_t sum = 0;
    for (const auto pixel : bottom) sum = sum * 31 + pixel;
    std::printf("3DS map %08x\n", sum);
}
void ctr::reset_stylus() {}
void ctr::read_stylus(int& x, int& y) { x = y = -1; }
void ctr::show_legend(bool) { clear_panel(bottom); }  // The host checks the launch artwork separately.
void ctr::hide_panel() { clear_panel(bottom); }

}  // namespace beyond
