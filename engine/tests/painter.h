// For the tests of how pictures are sent: a small window, a few things to draw in it, and dice.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "files.h"

namespace test {

using namespace beyond;

using Picture = std::vector<uint32_t>;

inline constexpr uint32_t kRed = 0xff0000ff, kGreen = 0xff00ff00, kBlue = 0xffff0000, kWhite = 0xffffffff;
inline constexpr int kSide = 32;

struct Painter {
    Graphics graphics;
    int texture = 0, block = 0;

    bool start(std::string& error) {
        if (!graphics.start(find, error)) return false;
        graphics.set_window(kSide, kSide);
        Pixels pixels{4, 4, {}};
        for (int i = 0; i < 4 * 4 * 4; i++) pixels.rgba.push_back(static_cast<uint8_t>(i % 4 == 3 ? 255 : 40 + i * 3));
        texture = graphics.add_texture(pixels);
        block = graphics.add_block();
        fill(kWhite);
        return true;
    }

    void fill(uint32_t colour) {
        const Vertex corners[4] = {{2, 2, colour, 0, 0}, {20, 3, colour, 1, 0}, {25, 28, colour, 1, 1}, {4, 22, colour, 0, 1}};
        graphics.fill_block(block, corners, 1);
    }

    void put(int from, float left, float top, float right, float bottom, uint32_t colour = kWhite) {
        Vertex* const corner = graphics.quads(1, from);
        corner[0] = {left, top, colour, 0, 0};
        corner[1] = {right, top, colour, 1, 0};
        corner[2] = {right, bottom, colour, 1, 1};
        corner[3] = {left, bottom, colour, 0, 1};
    }

    // All of a surface, or of the window
    void cover(int surface, uint32_t colour, int from = 0) {
        if (surface) graphics.set_target(surface);
        graphics.set_blending(false);
        put(from ? from : texture, 0, 0, kSide, kSide, colour);
        graphics.set_blending(true);
        if (surface) graphics.reset_target();
    }

    int fleeting(bool covers = false) {
        const int surface = graphics.add_surface(kSide, kSide);
        graphics.set_fleeting(surface, covers);
        return surface;
    }

    Picture look(int surface = 0) {
        Picture pixels(kSide * kSide);
        graphics.read(surface, {0, 0, kSide, kSide}, reinterpret_cast<uint8_t*>(pixels.data()));
        return pixels;
    }
};

struct Chance {
    uint32_t state;
    int below(int end) {
        state = state * 1664525u + 1013904223u;
        return static_cast<int>((state >> 8) % static_cast<uint32_t>(end));
    }
    uint32_t colour() { return static_cast<uint32_t>(below(1 << 24)) | static_cast<uint32_t>(100 + below(156)) << 24; }
};

}  // namespace test
