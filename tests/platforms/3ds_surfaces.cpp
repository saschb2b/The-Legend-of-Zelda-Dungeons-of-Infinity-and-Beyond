// Run the 3DS render targets on SDL's software renderer, with the same crops as NovaPicture and oRender.
#include <SDL.h>

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>

#include "draw/drawing.h"

namespace {
SDL_Renderer* renderer;
void* find(const char* name) { return std::strcmp(name, "SDL_Renderer") == 0 ? renderer : nullptr; }

// Four patched tiles, each with a two-pixel border. Test both rows of the compact sheet and the last texel of each tile.
void tiles() {
    using namespace beyond;
    Game game;
    auto& page = game.textures.emplace_back();
    page.width = page.height = 24;
    auto& item = game.texture_items.emplace_back();
    item.source_width = item.target_width = item.source_height = item.target_height = 24;
    auto& set = game.tilesets.emplace_back();
    set.picture = 0;
    set.tile_width = set.tile_height = 8;
    set.border_x = set.border_y = set.columns = 2;
    set.frames = 1;
    set.tile_ids = {0, 0, 1, 2, 3};
    for (int tile = 0; tile < 4; ++tile) {
        auto& patch = page.patches.emplace_back();
        patch.x = 2 + tile % 2 * 12;
        patch.y = 2 + tile / 2 * 12;
        patch.pixels.width = patch.pixels.height = 8;
        for (int i = 0; i < 64; ++i) {
            patch.pixels.rgba.insert(patch.pixels.rgba.end(), {static_cast<uint8_t>(tile), static_cast<uint8_t>(i), 0, 255});
        }
    }
    Drawing draw;
    std::string error;
    assert(draw.start(game, find, error));
    page.patches.clear();  // the compact page must already be in the cache when drawing starts
    auto& chip = draw.graphics;
    chip.set_window(400, 240);
    const auto* source = draw.find_tile_set(0);
    assert(source && chip.width(source->texture) == 16 && chip.height(source->texture) == 16);
    // Three 4 MiB pages would only just fit without the tiles. The oldest of the three should give way.
    int decoded = 0;
    const auto before = chip.memory();
    for (int i = 0; i < 3; ++i) {
        const int sprite = chip.add_page(1024, 1024, [&](Pixels& picture) {
            ++decoded;
            picture.width = picture.height = 1024;
            picture.rgba.resize(4 * 1024 * 1024);
            return true;
        });
        const Vertex points[] = {{0, 0, 0xffffffff, 0, 0}, {8, 0, 0xffffffff, 1, 0}, {8, 8, 0xffffffff, 1, 1}, {0, 8, 0xffffffff, 0, 1}};
        std::copy_n(points, 4, chip.quads(1, sprite));
        chip.end_picture();
    }
    assert(decoded == 3 && chip.memory() - before == 8 * 1024 * 1024);
    {
        TileMap map(chip, *source, 2, 2, {1, 2, 3, 4});
        map.draw(0, 0, 0);
        chip.end_picture();
        uint8_t pixels[16][16][4];
        chip.read(0, {0, 0, 16, 16}, &pixels[0][0][0]);
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                const auto* at = pixels[y][x];
                assert(at[0] == y / 8 * 2 + x / 8 && at[1] == y % 8 * 8 + x % 8 && at[3] == 255);
            }
        }
    }
    draw.stop();
}
}

int main() {
    using namespace beyond;
    SDL_Surface* screen = SDL_CreateRGBSurfaceWithFormat(0, 400, 240, 32, SDL_PIXELFORMAT_RGBA32);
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
    // Only the intermediate blur can shrink. Both the finished backdrop and the companion
    // are read in their own pixels, including touch targets close to the right edge.
    const size_t pages = chip.memory();
    const int blur = chip.add_surface(512, 384);
    assert(chip.width(blur) == 512 && chip.height(blur) == 384);
    assert((chip.detail(blur) == Graphics::Detail{0.5f, 0.5f}));
    const int backdrop = chip.add_surface(160, 120), lower = chip.add_surface(320, 240);
    assert(chip.detail(backdrop) == Graphics::Detail{} && chip.detail(lower) == Graphics::Detail{});
    assert(chip.memory() - pages == 4 * (256 * 192 + 160 * 120 + 320 * 240));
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
    tiles();
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(screen);
    std::puts("3DS: 818752 bytes for three targets, 256x192 blur, full LCDs, room and warp crops at 400x240, logical readback, compact tile interiors");
}
