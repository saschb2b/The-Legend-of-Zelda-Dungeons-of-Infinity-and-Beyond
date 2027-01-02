// An ARM test with no original, game scripts or SD files. A misplaced axis, sample, channel or cache update changes the verdict.
#include "../../platforms/3ds/accelerator.h"

#include <3ds.h>
#include <citro3d.h>

#include <cstdio>

// Azahar also permits CPU access to VRAM. Require the SDK transfers even when an
// accidental CPU copy would produce exactly the right pixels in the emulator.
namespace {
unsigned uploaded = 0, downloaded = 0;
const void* flushed = nullptr;
const void* pending = nullptr;
u32 flushed_bytes = 0, pending_bytes = 0;
bool valid = true, in_frame = false;

bool video(const void* address) { return reinterpret_cast<uintptr_t>(address) - OS_VRAM_VADDR < OS_VRAM_SIZE; }
}  // namespace

extern "C" {
u32 __ctru_linear_heap_size = 6 * 1024 * 1024;
u32 __stacksize__ = 1024 * 1024;

bool __real_C3D_TexInitWithParams(C3D_Tex*, C3D_TexCube*, C3D_TexInitParams);
bool __wrap_C3D_TexInitWithParams(C3D_Tex* tex, C3D_TexCube* cube, C3D_TexInitParams params) {
    // Force the fallback for glass and both formats of the odd-sized sprite.
    if (!params.onVram && ((params.width == 256 && params.height == 256) || (params.width == 16 && params.height == 16))) return false;
    return __real_C3D_TexInitWithParams(tex, cube, params);
}

bool __real_C3D_FrameBegin(u8);
bool __wrap_C3D_FrameBegin(u8 flags) { return in_frame = __real_C3D_FrameBegin(flags); }
void __real_C3D_FrameEnd(u8);
void __wrap_C3D_FrameEnd(u8 flags) {
    __real_C3D_FrameEnd(flags);
    in_frame = false;
}

Result __real_GSPGPU_FlushDataCache(const void*, u32);
Result __wrap_GSPGPU_FlushDataCache(const void* address, u32 bytes) {
    flushed = address;
    flushed_bytes = bytes;
    return __real_GSPGPU_FlushDataCache(address, bytes);
}
Result __real_GSPGPU_InvalidateDataCache(const void*, u32);
Result __wrap_GSPGPU_InvalidateDataCache(const void* address, u32 bytes) {
    if (pending == address && pending_bytes == bytes) pending = nullptr;
    return __real_GSPGPU_InvalidateDataCache(address, bytes);
}

void __real_C3D_SyncTextureCopy(u32*, u32, u32*, u32, u32, u32);
void __wrap_C3D_SyncTextureCopy(u32* from, u32 in, u32* to, u32 out, u32 bytes, u32 flags) {
    const bool read = video(from);
    const void* stage = read ? to : from;
    if (read == video(to) || in_frame || pending || flushed != stage || flushed_bytes != bytes ||
        !bytes || bytes > 32 * 1024 || bytes % 32 || flags != GX_TRANSFER_RAW_COPY(1)) valid = false;
    if (read) {
        downloaded += bytes;
        pending = to;
        pending_bytes = bytes;
    } else uploaded += bytes;
    flushed = nullptr;
    __real_C3D_SyncTextureCopy(from, in, to, out, bytes, flags);
}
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
    if (!valid || pending || downloaded < 400 * 240 * 4 + 512 * 256 * 4 || uploaded < 256 * 256 * 4) return false;

    // Last tile is incomplete on both axes. Updating one row must preserve its neighbours.
    auto* sprite = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 13, 11);
    uint32_t patch_pixels[11][13];
    for (auto& row : patch_pixels) for (auto& pixel : row) pixel = orange;
    if (!sprite || SDL_UpdateTexture(sprite, nullptr, patch_pixels, sizeof patch_pixels[0])) return false;
    begin_room(1);
    const unsigned before = uploaded;
    if (!clear(1, room, wall) || !patch(1, room, sprite, 10, 10, 13, 11, 0, 0, 1, 1)) return false;
    const SDL_Rect edge{12, 9, 1, 1};
    if (SDL_UpdateTexture(sprite, &edge, &blue, 4)) return false;
    changed(sprite, 9, 1);
    if (!patch(1, room, sprite, 30, 10, 13, 11, 0, 0, 1, 1) || uploaded - before != (16 * 16 + 16 * 8) * 4) return false;
    resolve(1, room);
    if (SDL_SetRenderTarget(renderer, room) || !read(22, 19, orange) || !read(42, 19, blue) || !read(42, 20, orange) || !read(42, 10, orange)) return false;
    if (SDL_SetRenderTarget(renderer, nullptr)) return false;
    discard(sprite);

    // Reuse the same dimensions for alpha coverage. Exercise glass bands straddling a stage boundary.
    const SDL_Vertex mask[] = {{{10, 10}, {240, 128, 19, 255}, {0, 0}}, {{23, 10}, {240, 128, 19, 255}, {1, 0}},
                               {{23, 21}, {240, 128, 19, 255}, {1, 1}}, {{10, 21}, {240, 128, 19, 255}, {0, 1}}};
    const unsigned old = uploaded;
    if (!clear(1, room, wall) || !draw(1, room, renderer, sprite, mask, 4, {}, SDL_BLENDMODE_BLEND, false, true) ||
        uploaded - old != 16 * 16) return false;
    Lens glass{72, 0, 1, 0, field};
    glass.serial = 1;
    glass.window_top = 13;
    glass.window_bottom = 75;
    glass.windows = [](const void*, int y, uint32_t* row) { for (int i = 0; i < 256; ++i) row[i] = y < 32 ? 0xff1380f0u : 0xffe20830u; };
    if (!project_room(glass) || uploaded - old != 16 * 16 + 256 * 80 * 4) return false;
    resolve(1, room);
    if (SDL_SetRenderTarget(renderer, room) || !read(22, 20, orange) || !read(128, 13, orange) || !read(128, 74, blue)) return false;
    if (SDL_SetRenderTarget(renderer, nullptr)) return false;
    discard(sprite);
    SDL_DestroyTexture(sprite);
    if (present_room()) return false;
    discard(room);

    // The game's 1000-square tile sheet uses RGBA5551 with a 1024-pixel pitch.
    auto* sheet = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 1000, 1000);
    if (!sheet || SDL_SetRenderTarget(renderer, sheet) || SDL_SetRenderDrawColor(renderer, 0, 255, 0, 255) ||
        SDL_RenderClear(renderer) || SDL_SetRenderTarget(renderer, nullptr)) return false;
    begin_room(1);
    const unsigned prior = uploaded;
    if (!clear(1, room, wall) || !patch(1, room, sheet, 4, 4, 8, 8, 0.992f, 0.992f, 1, 1)) return false;
    if (uploaded - prior != 1000 * 1024 * 2) return false;
    resolve(1, room);
    if (SDL_SetRenderTarget(renderer, room) || !read(11, 11, 0xff00ff00u) || SDL_SetRenderTarget(renderer, nullptr)) return false;
    discard(sheet);
    SDL_DestroyTexture(sheet);
    if (present_room() || !valid || pending) return false;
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
    return stress_ok && valid && !pending && lcd->w == 400 && lcd->h == 240;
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
