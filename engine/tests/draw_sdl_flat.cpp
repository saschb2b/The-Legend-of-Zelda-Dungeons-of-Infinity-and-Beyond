// The same path on the PC as on a handheld, including a trip through a surface.
#if defined(BEYOND_SDL_FLAT)
#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "draw/graphics.h"
#include "draw/sdl_flat.h"

#if defined(__3DS__)
#include "draw/drawing.h"
#include "tests/archives.h"
#endif

namespace {
SDL_Renderer* renderer;
void* find(const char* name) { return std::strcmp(name, "SDL_Renderer") == 0 ? renderer : nullptr; }

#if defined(__3DS__)
// Model a fragmented 3DS heap. Small requests still succeed, a new full letter texture cannot fit.
SDL_malloc_func allocate = nullptr;
size_t unavailable = 0;
void* SDLCALL limited(size_t bytes) {
    return unavailable && bytes >= unavailable ? nullptr : allocate(bytes);
}

// A language with more characters than a page. The first draw can still be queued
// when we change languages, and menu names must be available in both.
bool extra_letters() {
    using namespace beyond;
    const std::string signs = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    std::vector<uint8_t> world(1600 * signs.size(), 144);
    for (int i = 0; i < 256; ++i) world[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
    const auto files = make_archive({
        {"letters/ja/signs", bytes_of(signs)}, {"letters/ja/pixels", std::vector<uint8_t>(800 * signs.size(), 192)},
        {"letters/ja/heading", std::vector<uint8_t>(1600 * signs.size(), 120)}, {"letters/ja/world", world},
        {"letters/names/signs", bytes_of("!")}, {"letters/names/pixels", std::vector<uint8_t>(800, 255)},
        {"letters/names/heading", std::vector<uint8_t>(1600, 144)}, {"letters/names/world", std::vector<uint8_t>(1600, 128)},
    });
    Archive pack;
    Drawing drawing;
    auto& graphics = drawing.graphics;
    std::string error;
    if (!pack.open(view(files), error) || !graphics.start(find, error)) return false;
    LetterPages extra;
    extra.read(pack, "ja");
    if (extra.signs.size() != signs.size() + 1 || extra.world.capacity() >= world.size() / 2) return false;
    // The compressed form must preserve every level of coverage, including the two cutoffs.
    Pixels glyph{40, 40, std::vector<uint8_t>(40 * 40 * 4)};
    extra.paint(glyph, 0, 0, 0, "sNovaSans");
    SdlFlat::letters(glyph, "sNovaSans");
    for (size_t i = 0; i < 1600; ++i) {
        if (glyph.rgba[i * 4 + 3] != std::clamp((world[i] - 112) * 8, 0, 255)) return false;
    }
    graphics.set_window(960, 544);
    const int sprite = drawing.add_sprite({20, 620, std::vector<uint8_t>(20 * 620 * 4, 255)}, 1, 0, 0);
    const LetterSheet original{{'#'}, {}};
    const int title = drawing.add_letters(sprite, original, 0, "sNovaSerif");
    const auto before = graphics.memory();
    drawing.use_letters(pack, "ja");
    const int text = drawing.add_letters(sprite, original, 0, "sNovaSans");
    const int small = drawing.add_letters(sprite, original, 0, "sNovaLetters");
    if (graphics.memory() != before) return false;
    // The final rows of the original sheet cross a page boundary. Their floating
    // point edges must still reach the same source texel when SDL truncates them.
    const Drawing::Font* pixel_font = drawing.find_font(small);
    if (!pixel_font || !pixel_font->find('2')) return false;
    const auto& edge = pixel_font->find('2')->picture;
    const int height = graphics.height(edge.texture);
    const float step = 1.0f / 620;
    const int last = static_cast<int>((560 * step + 20 * step) * 620) - 560;
    if (height > 40 || static_cast<int>(edge.v2 * static_cast<float>(height)) != last) return false;
    graphics.clear(0xff000000);
    drawing.set_font(title);
    if (drawing.text_width("A9!") != 150) return false;
    drawing.text(0, 0, "A");
    drawing.set_font(small);
    drawing.text(80, 0, "9");
    drawing.set_font(text);
    drawing.text(120, 0, "9");
    drawing.use_letters(pack, "en");
    if (drawing.find_font(text)->find('9') || drawing.text_width("!") != 50) return false;
    drawing.text(200, 0, "!");
    graphics.end_picture();
    const auto ink = [&](int x, int expected) {
        uint8_t sample[4]{};
        graphics.read(0, {x + 8, 8, 1, 1}, sample);
        return std::abs(sample[0] - expected) <= 1;
    };
    const bool good = ink(0, 64) && ink(80, 192) && ink(120, 255) && ink(200, 128);
    drawing.stop();
    return good;
}

// Text at the end of a distance sheet grows its SDL copy. Draw the first glyph again
// to check the original coordinates and coverage after growing and to catch a second resize.
bool letter_rows(beyond::Graphics& graphics) {
    using namespace beyond;
    int decodes = 0;
    const int font = graphics.add_page(16, 1300, [&](Pixels& sheet) {
        ++decodes;
        sheet = {16, 1300, std::vector<uint8_t>(16 * 1300 * 4)};
        // Colour only the final two source rows of each eight-row glyph after downsampling.
        for (size_t i = 0; i < 16 * 4 * 4; i += 4) {
            sheet.rgba[16 * 12 * 4 + i] = 120;
            sheet.rgba[sheet.rgba.size() - i - 4] = 144;
        }
        SdlFlat::letters(sheet, "sNovaSerif");
        return true;
    });
    SdlFlat::prepare_letters(graphics, font, "sNovaSerif");
    const auto draw = [&](float top, float bottom) {
        graphics.clear(0xff000000);
        const Vertex points[] = {{0, 0, 0xffffffff, 0, top}, {16, 0, 0xffffffff, 1, top},
                                 {16, 16, 0xffffffff, 1, bottom}, {0, 16, 0xffffffff, 0, bottom}};
        std::copy_n(points, 4, graphics.quads(1, font));
        graphics.end_picture();
        uint8_t sample[4];
        graphics.read(0, {8, 15, 1, 1}, sample);
        return sample[0];
    };
    constexpr float height = 8.0f / 650;
    const auto first = draw(0, height);
    const auto small = graphics.memory();
    const auto last = draw(1 - height, 1);
    const auto large = graphics.memory();
    const auto again = draw(0, height);
    const bool good = decodes == 1 && first >= 63 && first <= 64 && last == 255 && first == again &&
                      large > small && graphics.memory() == large;
    graphics.remove_texture(font);
    return good;
}

// Upload the top of a sprite sheet while a whole page cannot fit. Each independent
// consumer must still reach the last row, then the first again without another upload.
bool sprite_rows(beyond::Graphics& graphics) {
    using namespace beyond;
    Pixels pixels{512, 512, std::vector<uint8_t>(512 * 512 * 4, 255)};
    for (size_t i = 0; i < pixels.rgba.size(); i += 4) pixels.rgba[i] = i < 512 * 496 * 4 ? 23 : 217;
    const auto png = write_png(pixels);
    const int surface = graphics.add_surface(16, 16);
    for (int use = 0; use < 3; ++use) {
        const int sprite = graphics.add_page(512, 512, [](Pixels&) { return false; });
        SdlFlat::stream_page(graphics, sprite, {png.data(), png.size()}, false);
        const auto copy = [&](int row) {
            graphics.copy(surface, 0, 0, sprite, {0, row, 16, 16});
            uint8_t sample[4]{};
            graphics.read(surface, {8, 15, 1, 1}, sample);
            return sample[0];
        };
        unavailable = 768 * 1024;
        const auto first = copy(0);
        unavailable = 0;
        const auto small = graphics.memory();
        if (use == 0) {
            if (copy(496) != 217) return false;
        } else if (use == 1) {
            uint32_t last = 0;
            graphics.read_tile(sprite, {8, 511, 1, 1}, &last);
            if (*reinterpret_cast<uint8_t*>(&last) != 217) return false;
        } else {
            // With no palette texture the room shader falls back to the original page.
            const int shader = graphics.add_shader("shd_PixelRender", "", "");
            const float one = 1;
            const int on = 1;
            graphics.set_shader(shader);
            graphics.set_uniform(graphics.find_uniform(shader, "Alpha"), &one, 1);
            graphics.set_uniform(graphics.find_uniform(shader, "PaletteStatus"), &on, 1);
            graphics.set_uniform(graphics.find_uniform(shader, "u_paletteId"), &one, 1);
            graphics.set_stage(graphics.find_sampler(shader, "u_palTexture"), 0);
            constexpr float top = 496.0f / 512;
            const Vertex points[] = {{0, 0, 0xffffffff, 0, top}, {16, 0, 0xffffffff, 1, top},
                                     {16, 16, 0xffffffff, 1, 1}, {0, 16, 0xffffffff, 0, 1}};
            std::copy_n(points, 4, graphics.quads(1, sprite));
            graphics.set_shader(-1);
            graphics.end_picture();
            uint8_t last[4]{};
            graphics.read(0, {8, 15, 1, 1}, last);
            if (last[0] != 217) return false;
        }
        const auto large = graphics.memory();
        if (first != 23 || large <= small || copy(0) != first || graphics.memory() != large) return false;
        graphics.remove_texture(sprite);
        graphics.end_picture();
    }
    graphics.remove_texture(surface);
    return true;
}

// Follow NovaMapSheet from the raw room colours through the plan into the paper. Check both resolutions and a nonzero source origin.
bool parchment(beyond::Graphics& graphics) {
    using namespace beyond;
    const auto quad = [&](int surface, float side, float from = 0, float to = 1) {
        const Vertex points[] = {{0, 0, 0xffffffff, from, from}, {side, 0, 0xffffffff, to, from},
                                 {side, side, 0xffffffff, to, to}, {0, side, 0xffffffff, from, to}};
        std::copy_n(points, 4, graphics.quads(1, surface));
    };
    const auto set = [&](const char* name, std::initializer_list<float> values) {
        graphics.set_uniform(graphics.find_uniform(graphics.shader(), name), values.begin(), values.size());
    };
    const auto pixel = [&](int surface, int x, int y) {
        SDL_Color result{};
        graphics.read(surface, {x, y, 1, 1}, reinterpret_cast<Uint8*>(&result));
        return result;
    };
    const int rooms = graphics.add_surface(256, 256), plan = graphics.add_surface(256, 256), half = graphics.add_surface(128, 128);
    const int sheet = graphics.add_surface(64, 64);
    const int paper = graphics.add_shader("shd_NovaParchment", "", ""), ink = graphics.add_shader("shd_NovaInk", "", "");
    graphics.end_picture();  // Send the initial surface clears before filling the room colours.
    // Explored floor, explored wall, a room seen only on a map and its walls. Doors come from a different sprite.
    SDL_Color row[64];
    std::fill_n(row, 16, SDL_Color{0, 58, 84, 255});
    std::fill_n(row + 16, 16, SDL_Color{0, 84, 124, 255});
    std::fill_n(row + 32, 16, SDL_Color{12, 12, 12, 255});
    std::fill_n(row + 48, 16, SDL_Color{64, 64, 64, 255});
    for (int y = 104; y < 152; ++y) graphics.fill_texture(rooms, {96, y, 64, 1}, row);
    const SDL_Color doors[] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {255, 0, 0, 0}};
    graphics.fill_texture(rooms, {96, 104, 3, 1}, doors);
    graphics.set_blending(false);
    graphics.set_target(plan);
    graphics.set_shader(graphics.add_shader("shd_NovaPlan", "", ""));
    quad(rooms, 256);
    graphics.set_shader(-1);
    graphics.reset_target();
    graphics.set_target(half);
    graphics.set_filter(true);
    quad(plan, 128);
    graphics.set_filter(false);
    graphics.reset_target();
    graphics.set_blending(true);
    graphics.end_picture();
    if (pixel(plan, 96, 104).r != 255 || pixel(plan, 97, 104).b != 255 || pixel(plan, 98, 104).r ||
        pixel(plan, 120, 120).g != 255 || pixel(plan, 152, 120).a != 255 || pixel(rooms, 120, 120).b != 124) return false;

    for (int size : {256, 128}) {
        graphics.set_target(sheet);
        graphics.clear(0);
        graphics.set_shader(paper);
        set("u_Place", {0, 0});
        set("u_Sheet", {64, 64, 1, 7});
        set("u_Look", {1, 1, 1, 2});
        set("u_Light", {1, 1, 1, 1});
        set("u_Paint", {1, 1, 1, 0});
        quad(0, 64);
        graphics.set_shader(ink);
        const auto scale = static_cast<float>(size);
        set("u_Size", {scale});
        set("u_Plan", {scale, 256 / scale, size == 256 ? 1.0f : 0.0f, 7});
        set("u_Ground", {0, 1, 0, 0.8f});
        set("u_Wall", {0, 0, 1, 0.9f});
        set("u_Line", {0.17f, 0.1f, 0.05f});
        graphics.set_clip({4, 0, 60, 64});
        quad(size == 256 ? plan : half, 64, 96.0f / 256, 160.0f / 256);
        graphics.set_shader(-1);
        graphics.reset_target();
        graphics.end_picture();
        const auto floor = pixel(sheet, 8, 24), wall = pixel(sheet, 24, 24), unseen = pixel(sheet, 40, 24), clipped = pixel(sheet, 2, 24);
        if (floor.g <= floor.r || floor.g <= floor.b || (wall.b > wall.g) != (size == 256)) return false;
        if (unseen.r <= unseen.g || unseen.g <= unseen.b || clipped.g > clipped.r || pixel(sheet, 0, 0).a == 255) return false;
    }
    for (const int surface : {rooms, plan, half, sheet}) graphics.remove_texture(surface);
    return true;
}
#endif
}

int main() {
    using namespace beyond;
#if defined(__3DS__)
    SDL_calloc_func zero;
    SDL_realloc_func resize;
    SDL_free_func release;
    SDL_GetMemoryFunctions(&allocate, &zero, &resize, &release);
    if (SDL_SetMemoryFunctions(limited, zero, resize, release)) return 20;
#endif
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
    if (!good) return 3;

    // A selected menu item still shows its contents. Repeating the picture should not decode the page again.
    int reads = 0;
    const int page = graphics.add_page(1, 1, [&](Pixels& picture) {
        ++reads;
        picture = {1, 1, {12, 31, 52, 255}};
        return true;
    });
    const int light = graphics.add_shader("shd_NovaLight", "", "");
    const float box[]{64, 128, 80, 144}, look[]{1, 1, 4, 1}, gold[]{1, 1, 0};
    for (int i = 0; i < 2; ++i) {
        rectangle(page, 0xffffffff, 64, 128);
        graphics.set_shader(light);
        graphics.set_uniform(graphics.find_uniform(light, "u_Box"), box, 4);
        graphics.set_uniform(graphics.find_uniform(light, "u_Look"), look, 4);
        graphics.set_uniform(graphics.find_uniform(light, "u_Colour"), gold, 3);
        rectangle(0, 0xffffffff, 64, 128);
        graphics.set_shader(-1);
        graphics.end_picture();
    }
    graphics.read(0, {64, 128, 16, 16}, pixels);
    if (reads != 1 || !right(pixels, 255, 255, 0) || !right(pixels + 4 * (8 * 16 + 8), 12, 31, 52)) return 4;

    // One sheet carries the shape and the level. With half a heart only the bottom should be red.
    const int heart = graphics.add_page(1, 2, [](Pixels& picture) {
        picture = {1, 2, {230, 0, 192, 255, 230, 0, 64, 255}};
        return true;
    });
    graphics.set_shader(graphics.add_shader("shd_NovaHeart", "", ""));
    rectangle(heart, 0xff000080, 64, 128);
    graphics.end_picture();
    graphics.read(0, {64, 128, 16, 16}, pixels);
    if (pixels[4 * (3 * 16 + 8)] > 64 || pixels[4 * (12 * 16 + 8)] < 160) return 5;
    // A row that falls a fraction of a pixel short after projection must stay on the same scanline.
    graphics.set_shader(-1);
    for (const SDL_Point size : {SDL_Point{400, 240}, SDL_Point{854, 480}, SDL_Point{960, 544}}) {
        graphics.set_window(size.x, size.y);
        graphics.clear(0xff000000);
        rectangle(red, 0xffffffff, 16, 8);
        graphics.end_picture();
        graphics.read(0, {24, 7, 1, 18}, pixels);
        for (int row = 0; row < 18; ++row) {
            const auto* pixel = pixels + 4 * row;
            if (!(row == 0 || row == 17 ? right(pixel, 0, 0, 0) : right(pixel, 227, 41, 28))) {
                std::fprintf(stderr, "Unexpected row %d at %d x %d\n", row + 7, size.x, size.y);
                return 6;
            }
        }
    }
    // A tile turned clockwise. One diagonal alone cannot tell a turn from a mirror.
    const int tile = graphics.add_texture({2, 2, {230, 0, 0, 255, 0, 190, 0, 255, 0, 0, 160, 255, 204, 204, 0, 255}});
    const Vertex turns[] = {{0, 0, 0xffffffff, 0, 1}, {16, 0, 0xffffffff, 0, 0},
                            {16, 16, 0xffffffff, 1, 0}, {0, 16, 0xffffffff, 1, 1}};
    const int tiles = graphics.add_block();
    graphics.fill_block(tiles, turns, 1);
    graphics.draw_block(tiles, tile);
    graphics.end_picture();
    graphics.read(0, {0, 0, 16, 16}, pixels);
    if (!right(pixels, 0, 0, 160) || !right(pixels + 4 * 15, 230, 0, 0) || !right(pixels + 4 * 255, 0, 190, 0)) return 7;

    // The room shader reads alpha separately and recolours sprites from the selected column.
    const int palette = graphics.add_page(2, 1, [](Pixels& picture) {
        picture = {2, 1, {12, 31, 52, 255, 201, 168, 50, 255}};
        return true;
    });
    const int room = graphics.add_shader("shd_PixelRender", "", "");
    graphics.set_shader(room);
    const float uv[] = {0.25f, 0.5f, 1, 1}, one = 1;
    const int enabled = 1;
    graphics.set_uniform(graphics.find_uniform(room, "Alpha"), &one, 1);
    graphics.set_uniform(graphics.find_uniform(room, "PaletteStatus"), &enabled, 1);
    graphics.set_uniform(graphics.find_uniform(room, "u_Uvs"), uv, 4);
    graphics.set_uniform(graphics.find_uniform(room, "u_paletteId"), &one, 1);
    graphics.set_stage(graphics.find_sampler(room, "u_palTexture"), palette);
    for (int i = 0; i < 2; ++i) {
        rectangle(page, 0x7fffffff, 64, 128);
        graphics.end_picture();
    }
    graphics.read(0, {64, 128, 16, 16}, pixels);
    if (reads != 2 || !right(pixels + 4 * (8 * 16 + 8), 201, 168, 50)) return 8;
#if defined(__3DS__)
    // A hit tints the palette result for this draw only. The next draw reuses the unchanged page.
    const float flash[] = {1, 0, 0, 1};
    const int disabled = 0;
    graphics.set_uniform(graphics.find_uniform(room, "Color_Status"), &enabled, 1);
    graphics.set_uniform(graphics.find_uniform(room, "Color_Tint"), flash, 4);
    rectangle(page, 0xffffffff, 64, 128);
    graphics.set_uniform(graphics.find_uniform(room, "Color_Status"), &disabled, 1);
    rectangle(page, 0xffffffff, 80, 128);
    graphics.end_picture();
    graphics.read(0, {64, 128, 32, 1}, pixels);
    if (!right(pixels, 255, 126, 126) || !right(pixels + 16 * 4, 201, 168, 50) || reads != 2) return 15;
    if (!parchment(graphics)) return 16;
    // Sprite pages and small lettering upload from the same PNG. The glyph coverage comes from the red channel.
    const auto png = write_png(Pixels{2, 1, {255, 0, 0, 255, 0, 255, 0, 255}});
    graphics.set_shader(-1);
    graphics.clear(0xff000000);
    for (const bool glyphs : {false, true}) {
        const int stream = graphics.add_page(2, 1, [](Pixels&) { return false; });
        SdlFlat::stream_page(graphics, stream, {png.data(), png.size()}, glyphs);
        rectangle(stream, 0xffffffff, glyphs ? 80 : 64, 128);
        graphics.end_picture();
        graphics.remove_texture(stream);
    }
    graphics.read(0, {64, 128, 32, 1}, pixels);
    if (!right(pixels, 255, 0, 0) || !right(pixels + 12 * 4, 0, 255, 0) || !right(pixels + 16 * 4, 255, 255, 255) ||
        !right(pixels + 28 * 4, 0, 0, 0)) return 17;
    if (!letter_rows(graphics)) return 23;
    if (!sprite_rows(graphics)) return 24;
    // Oversized distance fonts keep their logical size. Each group of four samples covers half a pixel.
    int sheets = 0;
    const int letters = graphics.add_page(256, 1050, [&](Pixels& sheet) {
        ++sheets;
        sheet = {256, 1050, std::vector<uint8_t>(256 * 1050 * 4)};
        for (size_t i = 0; i < sheet.rgba.size(); i += 8) sheet.rgba[i] = 255;
        SdlFlat::letters(sheet, "sNovaSans");
        return true;
    });
    SdlFlat::prepare_letters(graphics, letters, "sNovaSans");
    // Repeat prepare_letters must be a safe no-op without calling the cleared decoder.
    SdlFlat::prepare_letters(graphics, letters, "sNovaSans");
    if (graphics.width(letters) != 256 || graphics.height(letters) != 1050 || graphics.detail(letters).down != 0.5f || sheets != 1) return 9;
    graphics.set_shader(-1);
    for (int pass = 0; pass < 2; ++pass) {
        graphics.clear(0xff000000);
        rectangle(letters, 0xffffffff, 64, 128);
        graphics.end_picture();
        graphics.read(0, {64, 128, 16, 16}, pixels);
        if (sheets != 1 || pixels[0] < 126 || pixels[0] > 129 || pixels[4 * 255] != pixels[0]) return 10;
    }
    // A room change reclaims unused textures and spare surfaces but can reuse the HUD on a fragmented heap.
    const int temp_tex = graphics.add_empty_texture(64, 64, false);
    const int temp_surf = graphics.add_surface(64, 64);
    graphics.end_picture();
    const size_t before_drop = graphics.memory();
    graphics.remove_texture(temp_tex);
    graphics.remove_texture(temp_surf);
    SdlFlat::before_room(graphics);
    if (graphics.memory() + 2 * 64 * 64 * 4 > before_drop) return 11;
    unavailable = 256 * 1024;
    if (SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 128, 525)) return 21;
    graphics.clear(0xff000000);
    rectangle(letters, 0xffffffff, 64, 128);
    graphics.end_picture();
    unavailable = 0;
    graphics.read(0, {64, 128, 16, 16}, pixels);
    if (sheets != 1 || pixels[0] < 126 || pixels[0] > 129 || pixels[4 * 255] != pixels[0]) return 22;

    // Matching-size replaceable pages past the cache budget evict and reuse SDL textures cleanly.
    const size_t base_memory = graphics.memory();
    int big_pages[15]{};
    for (int i = 0; i < 15; ++i) {
        const uint8_t r = static_cast<uint8_t>(20 + i * 15), g = static_cast<uint8_t>(230 - i * 12), b = static_cast<uint8_t>(40 + i * 10);
        big_pages[i] = graphics.add_page(512, 512, [r, g, b](Pixels& out) {
            out.width = 512;
            out.height = 512;
            out.rgba.resize(512 * 512 * 4);
            for (size_t j = 0; j < out.rgba.size(); j += 4) {
                out.rgba[j + 0] = r;
                out.rgba[j + 1] = g;
                out.rgba[j + 2] = b;
                out.rgba[j + 3] = 255;
            }
            return true;
        });
    }
    for (int i = 0; i < 15; ++i) {
        graphics.clear(0xff000000);
        rectangle(big_pages[i], 0xffffffff, 64, 128);
        graphics.end_picture();
        graphics.read(0, {64, 128, 16, 16}, pixels);
        const int r = 20 + i * 15, g = 230 - i * 12, b = 40 + i * 10;
        if (!right(pixels + 4 * (8 * 16 + 8), r, g, b)) return 13;
        if (graphics.memory() > base_memory + (static_cast<size_t>(BEYOND_SDL_PAGES_MB) << 20)) return 14;
    }
    // Accidental heart shader on an evicted alpha-only letter sheet must not invoke empty decode().
    const int heart_shader = graphics.add_shader("shd_NovaHeart", "", "");
    graphics.set_shader(heart_shader);
    graphics.clear(0xff000000);
    rectangle(letters, 0xffffffff, 64, 128);
    graphics.end_picture();
    graphics.set_shader(-1);
    // Evicted half-res letter sheets stream back from stored alpha without re-running the original PNG decoder.
    graphics.clear(0xff000000);
    rectangle(letters, 0xffffffff, 64, 128);
    graphics.end_picture();
    graphics.read(0, {64, 128, 16, 16}, pixels);
    if (sheets != 1 || pixels[0] < 126 || pixels[0] > 129 || pixels[4 * 255] != pixels[0]) return 12;

    // Fill the 3DS cache with the letter sheet followed by eleven more recent sprite sheets.
    // The map still needs that lettering. Make room by dropping a sprite, without reloading the font.
    if (BEYOND_SDL_PAGES_MB == 12) {
        rectangle(letters, 0xffffffff, 64, 128);
        for (int i = 4; i < 15; ++i) rectangle(big_pages[i], 0xffffffff, 64, 128);
        graphics.end_picture();
        const size_t full = graphics.memory();
        const int backdrop = graphics.add_surface(512, 384);
        const size_t with_map = graphics.memory();
        if (with_map >= full || !graphics.is_surface(backdrop)) return 18;
        rectangle(letters, 0xffffffff, 64, 128);
        graphics.end_picture();
        if (graphics.memory() != with_map) return 19;
        graphics.remove_texture(backdrop);
    }
#endif
    graphics.stop();
#if defined(__3DS__)
    if (!extra_letters()) return 25;
#endif
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(screen);
    return 0;
}
#else
int main() { return 0; }
#endif
