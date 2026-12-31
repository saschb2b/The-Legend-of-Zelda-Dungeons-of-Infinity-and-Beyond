// Run the 3DS render targets on SDL's software renderer, with the same crops as NovaPicture and oRender.
#include <SDL.h>

#include <cassert>
#include <cstdio>
#include <cstring>

#include "draw/drawing.h"

namespace {
SDL_Renderer* renderer;
void* find(const char* name) { return std::strcmp(name, "SDL_Renderer") == 0 ? renderer : nullptr; }
}

int main() {
    using namespace beyond;
    SDL_Surface* screen = SDL_CreateRGBSurfaceWithFormat(0, 400, 240, 32, SDL_PIXELFORMAT_RGBA8888);
    renderer = SDL_CreateSoftwareRenderer(screen);
    Drawing draw;
    Graphics& chip = draw.graphics;
    std::string error;
    if (!renderer || !chip.start(find, error)) {
        std::fprintf(stderr, "%s %s\n", error.c_str(), SDL_GetError());
        return 1;
    }
    chip.set_window(400, 240);
    const size_t before = chip.memory();
    const int canvas = chip.add_surface(400, 240);
    chip.resize_surface(canvas, 1600, 900);
    const int room = chip.add_surface(1024, 896), mosaic = chip.add_surface(1024, 896);
    assert(chip.memory() - before == 4 * (400 * 225 + 2 * 256 * 224));
    assert(chip.width(canvas) == 1600 && chip.height(canvas) == 900);
    assert(chip.width(room) == 1024 && chip.height(room) == 896);
    const int map = chip.add_surface(256, 256);
    assert(chip.detail(map) == Graphics::Detail{});
    chip.set_blending(false);
    assert(chip.set_target(canvas));
    draw.clear(0x0000ff);
    // Paint the whole room green and the last column blue. Leave the two side panels red.
    chip.set_clip({288, 0, 1024, 896});
    draw.set_colour(0x00ff00);
    draw.rectangle(0, 0, 1600, 900, false);
    chip.set_clip({1308, 0, 4, 896});
    draw.set_colour(0xff0000);
    draw.rectangle(0, 0, 1600, 900, false);
    chip.reset_target();

    const auto check = [&](bool warp) {
        if (warp) {
            assert(chip.set_target(mosaic));
            draw.clear(0);
            draw.surface_part(canvas, 289, 0, 1023, 896, 0, 0);
            chip.reset_target();
            assert(chip.set_target(canvas));
            draw.surface(mosaic, 288, 0);
            chip.reset_target();
        }
        assert(chip.set_target(room));
        draw.surface_part(canvas, 288, 0, 1024, 896, 0, 0);
        chip.reset_target();
        draw.clear(0);
        draw.surface_stretched(room, 72, 8, 256, 224);
        draw.surface_part_ext(canvas, 0, 304, 288, 592, 0, 84, 0.25, 0.25, 0xffffff, 1);
        draw.surface_part_ext(canvas, 1312, 0, 288, 896, 328, 8, 0.25, 0.25, 0xffffff, 1);
        chip.end_picture();

        std::vector<uint8_t> pixels(400 * 240 * 4);
        chip.read(0, {0, 0, 400, 240}, pixels.data());
        for (int y = 0; y < 240; ++y) {
            for (int x = 0; x < 400; ++x) {
                const auto* at = pixels.data() + (y * 400 + x) * 4;
                const bool shown = y >= (x < 72 ? 84 : 8) && y < 232;
                const bool panel = x < 72 || x >= 328;
                if (at[0] != (shown && panel ? 255 : 0) || at[1] != (shown && !panel && x < 327 ? 255 : 0) ||
                    at[2] != (shown && x == 327 ? 255 : 0)) {
                    std::fprintf(stderr, "Crop %d, pixel %d,%d = %u %u %u\n", int(warp), x, y, at[0], at[1], at[2]);
                    return false;
                }
            }
        }
        return true;
    };
    assert(check(false));
    assert(check(true));
    // Reading the entire room must not request another reduced surface recursively.
    std::vector<uint8_t> full(1024 * 896 * 4);
    chip.read(room, {0, 0, 1024, 896}, full.data());
    assert(full[1] == 255 && full[full.size() - 2] == 255);
    chip.resize_surface(canvas, 400, 240);
    assert(chip.detail(canvas) == Graphics::Detail{});
    chip.stop();
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(screen);
    std::puts("3DS: 818752 bytes for three targets, full room and warp crops at 400x240, logical readback");
}
