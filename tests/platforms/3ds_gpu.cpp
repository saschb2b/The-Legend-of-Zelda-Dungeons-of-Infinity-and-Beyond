// An ARM test with no original, game scripts or SD files. A misplaced axis, sample, channel or cache update changes the verdict.
#include "../../platforms/3ds/accelerator.h"

#include <3ds.h>

#include <cstdio>

extern "C" {
u32 __ctru_linear_heap_size = 6 * 1024 * 1024;
u32 __stacksize__ = 1024 * 1024;
}

namespace {

using namespace beyond::ctr;

bool check(SDL_Surface* lcd, SDL_Renderer* renderer, SDL_Texture* room, SDL_Texture* tile) {
    constexpr uint32_t orange = 0xff1380f0u, green = 0xff13fc10u, blue = 0xffe20830u, wall = 0xff433264u, background = 0xff0f172fu;
    uint32_t pixels[8][8], field[56][64];
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) pixels[y][x] = y < 4 ? orange : x < 4 ? green : blue;
    }
    for (auto& row : field) for (auto& pixel : row) pixel = 0xff808080u;
    if (SDL_UpdateTexture(tile, nullptr, pixels, sizeof pixels[0])) return false;

    const auto patch = [&](unsigned target, SDL_Texture* dest, SDL_Texture* source, float x, float y, float w, float h,
                           float left, float top, float right, float bottom) {
        constexpr SDL_Color ink{255, 255, 255, 255};
        const SDL_Vertex corners[] = {{{x, y}, ink, {left, top}}, {{x + w, y}, ink, {right, top}},
                                      {{x + w, y + h}, ink, {right, bottom}}, {{x, y + h}, ink, {left, bottom}}};
        return draw(target, dest, renderer, source, corners, 4, {}, SDL_BLENDMODE_NONE, false);
    };
    const auto read = [&](int x, int y, uint32_t expected) {
        const SDL_Rect box{x, y, 1, 1};
        uint32_t colour = 0;
        return !SDL_RenderReadPixels(renderer, &box, SDL_PIXELFORMAT_RGBA32, &colour, 4) && colour == expected;
    };
    if (clear(1, room, wall)) return false;  // ordinary SDL until the game chooses a camera
    for (int frame = 0; frame < 4; ++frame) {
        begin_room(1);
        if (!clear(1, room, wall) || !patch(1, room, tile, 96, 44, 190, 115, 0, 0, 1, 1)) return false;
        if (frame == 0) {
            resolve(1, room);
            if (SDL_SetRenderTarget(renderer, room) || !read(128, 68, orange) || !read(225, 127, blue) || !read(27, 127, wall)) return false;
            if (SDL_SetRenderTarget(renderer, nullptr)) return false;
            for (auto& row : pixels) for (auto& pixel : row) if (pixel == green) pixel = blue;
            if (SDL_UpdateTexture(tile, nullptr, pixels, sizeof pixels[0])) return false;
            changed(tile, 4, 4);
        } else if (!project_room({72, 0, 0.93f, 0.0007f, field})) return false;
        if (!clear(0, nullptr, background) || !patch(0, nullptr, room, 72, 8, 256, 224, 72.0f / 400, 0, 328.0f / 400, 224.0f / 225)) return false;
        if (frame == 2) {
            // A letter takes only its coverage from the texture. Colour comes from its four corners.
            discard(tile);
            for (auto& row : pixels) for (auto& pixel : row) pixel = 0xff000000u;
            if (SDL_UpdateTexture(tile, nullptr, pixels, sizeof pixels[0])) return false;
            constexpr SDL_Color ink{240, 128, 19, 255};
            const SDL_Vertex corners[] = {{{8, 8}, ink, {0, 0}}, {{24, 8}, ink, {1, 0}}, {{24, 24}, ink, {1, 1}}, {{8, 24}, ink, {0, 1}}};
            if (!draw(0, nullptr, renderer, tile, corners, 4, {}, SDL_BLENDMODE_BLEND, true, true)) return false;
            resolve(0, nullptr);
            if (!read(16, 16, orange)) return false;
            discard(tile);
            if (!read(128, 110, blue) || !read(225, 110, blue) || !read(383, 110, background)) return false;
        }
        if (present_room() != (frame != 2)) return false;
        gspWaitForVBlank();
    }
    discard(tile);
    discard(room);
    // Regression: a frame with six 512x512 sprite pages plus an A8 letter sheet must stay on the PICA200
    // (evicting or flushing via wait() instead of resolving the room to CPU and disabling project_room).
    uint32_t left_wings[56][16], right_wings[56][16];
    for (int y = 0; y < 56; ++y) {
        for (int x = 0; x < 16; ++x) left_wings[y][x] = right_wings[y][x] = 0xff808080u;
    }
    SDL_Texture* pages[6]{};
    for (auto& p : pages) {
        p = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 512, 512);
        if (!p) return false;
    }
    SDL_Texture* letters = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 312, 814);
    if (!letters) return false;
    bool stress_ok = true;
    for (int frame = 0; frame < 2 && stress_ok; ++frame) {
        begin_room(1);
        stress_ok = clear(1, room, wall);
        for (int i = 0; i < 6 && stress_ok; ++i) {
            stress_ok = patch(1, room, pages[i], 72.0f + static_cast<float>(i * 16), 16.0f, 16.0f, 16.0f, 0, 0, 1, 1);
        }
        Lens lens{72, 0, 0.88f, 0.0012f, field};
        lens.margin = 64;
        lens.left_lights = left_wings;
        lens.right_lights = right_wings;
        if (stress_ok) stress_ok = project_room(lens);
        if (stress_ok) stress_ok = clear(0, nullptr, background);
        if (stress_ok) stress_ok = patch(0, nullptr, room, 40, 0, 320, 240, 72.0f / 400, 0, 328.0f / 400, 224.0f / 225);
        constexpr SDL_Color ink{255, 255, 255, 255};
        const SDL_Vertex glyph[] = {{{16, 16}, ink, {0, 0}}, {{32, 16}, ink, {1, 0}}, {{32, 32}, ink, {1, 1}}, {{16, 32}, ink, {0, 1}}};
        if (stress_ok) stress_ok = draw(0, nullptr, renderer, letters, glyph, 4, {}, SDL_BLENDMODE_BLEND, true, true);
        if (stress_ok) stress_ok = present_room();
        gspWaitForVBlank();
    }
    discard(letters);
    SDL_DestroyTexture(letters);
    for (auto* p : pages) {
        discard(p);
        SDL_DestroyTexture(p);
    }
    discard(room);
    return stress_ok && lcd->w == 400 && lcd->h == 240;
}

}  // namespace

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO)) return 1;
    gfxSet3D(false);
    auto* lcd = SDL_CreateRGBSurfaceWithFormat(0, 400, 240, 32, SDL_PIXELFORMAT_RGBA32);
    auto* renderer = SDL_CreateSoftwareRenderer(lcd);
    auto* room = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 400, 225);
    auto* tile = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 8, 8);
    beyond::ctr::open_room(lcd);
    const bool ok = lcd && renderer && room && tile && check(lcd, renderer, room, tile);
    beyond::ctr::close_room();
    consoleInit(GFX_BOTTOM, nullptr);
    std::printf("\n  3DS graphics test %s\n\n  Press START to exit.\n", ok ? "passed" : "failed");
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
    SDL_DestroyTexture(tile);
    SDL_DestroyTexture(room);
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(lcd);
    SDL_Quit();
    return ok ? 0 : 1;
}
