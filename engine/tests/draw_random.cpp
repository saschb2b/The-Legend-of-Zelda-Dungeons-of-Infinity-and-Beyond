// Draws random things twice: once everything is collected and sent together, and once it is sent after every step, as if nothing
// were known about OpenGL's state. If the pictures differ, Graphics has remembered something wrong or changed an order that matters.
//
//   test_draw_random [FIRST LAST]     scenes with these numbers, 1 to 60 without them
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kWindowWidth = 96, kWindowHeight = 64;

// Mixes two textures, with a uniform of floats and one of whole numbers.
constexpr std::string_view kVertexShader = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 colour;
varying vec2 place;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    colour = in_Colour;
    place = in_TextureCoord;
}
)";
constexpr std::string_view kFragmentShader = R"(
precision mediump float;
varying vec4 colour;
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform sampler2D other;
uniform vec3 tint;
uniform int kind;
void main() {
    vec4 one = texture2D(gm_BaseTexture, place) * colour, two = texture2D(other, place);
    gl_FragColor = kind == 0 ? one : kind == 1 ? two : vec4(one.rgb * tint + two.rgb, one.a);
}
)";

struct Scene {
    Graphics& graphics;
    TestDice dice;
    std::vector<int> surfaces = {};
    std::vector<int> targets = {};  // that are set, the present one last. The window is not in it
    int block = 0;
    int other = 0;                  // the texture that the shader reads as its second

    int number(int limit) { return static_cast<int>(dice.below(static_cast<size_t>(limit))); }
    float place(int limit) { return static_cast<float>(number(limit)); }
    uint32_t colour() { return dice.below(2) ? dice.roll() : dice.roll() | 0xff000000u; }
    int& any_surface() { return surfaces[dice.below(surfaces.size())]; }
    bool is_target(int surface) const { return std::find(targets.begin(), targets.end(), surface) != targets.end(); }
    int new_surface() { return graphics.add_surface(8 << number(3), 8 << number(3)); }  // often one of a size that was there before

    void begin() {
        graphics.set_view(0, 0, kWindowWidth, kWindowHeight, {0, 0, kWindowWidth, kWindowHeight});
        graphics.set_blend_mode(0);
        graphics.set_blending(true);
        graphics.set_colour_writes(true, true, true, true);
        graphics.set_filter(false);
        set_uniforms(1, 1, 1, 0);
        graphics.set_stage(1, 0);
        graphics.set_shader(-1);
        graphics.clear(0xff808080);
        for (int i = 0; i < 5; i++) surfaces.push_back(new_surface());
        block = graphics.add_block();
    }

    // Everything that can be seen afterwards.
    std::vector<uint32_t> end() {
        while (graphics.reset_target()) {}
        std::vector<uint32_t> all;
        surfaces.push_back(0);
        for (const int surface : surfaces) {
            const int width = surface ? graphics.width(surface) : kWindowWidth;
            const int height = surface ? graphics.height(surface) : kWindowHeight;
            const size_t before = all.size();
            all.resize(before + static_cast<size_t>(width * height));
            graphics.read(surface, {0, 0, width, height}, reinterpret_cast<uint8_t*>(all.data() + before));
            graphics.remove_texture(surface);
        }
        graphics.remove_block(block);
        return all;
    }

    void set_uniforms(float red, float green, float blue, int kind) {
        const float tint[] = {red, green, blue};
        graphics.set_shader(0);
        graphics.set_uniform(graphics.find_uniform(0, "tint"), tint, 3);
        graphics.set_uniform(graphics.find_uniform(0, "kind"), &kind, 1);
    }

    static void fill(Vertex* corner, float x, float y, float width, float height, uint32_t colour, const Rectangle& from) {
        corner[0] = {x, y, colour, from.left, from.top};
        corner[1] = {x + width, y, colour, from.right, from.top};
        corner[2] = {x + width, y + height, colour, from.right, from.bottom};
        corner[3] = {x, y + height, colour, from.left, from.bottom};
    }

    void draw() {
        const int target = graphics.target(), surface = any_surface();
        if (graphics.shader() >= 0 && other == target) graphics.set_shader(-1);  // nothing may read what it draws on
        const Graphics::Plain plain = graphics.plain();
        const Rectangle spot{plain.u, plain.v, plain.u, plain.v};
        switch (number(5)) {
            case 0:
                if (surface == target) return;
                fill(graphics.quads(1, surface), place(60), place(40), place(40), place(40), colour(), {0, 0, 1, 1});
                return;
            case 1: {
                Vertex* ends = graphics.lines(1, plain.texture);
                ends[0] = {place(60) + 0.5f, place(40) + 0.5f, colour(), plain.u, plain.v};
                ends[1] = {place(60) + 0.5f, place(40) + 0.5f, colour(), plain.u, plain.v};
                return;
            }
            case 2:
                if (dice.below(3) == 0) {
                    Vertex corners[8];
                    for (int i = 0; i < 8; i += 4) fill(corners + i, place(60), place(40), place(40), place(40), colour(), {0, 0, 1, 1});
                    graphics.fill_block(block, corners, 1 + number(2));
                }
                if (surface != target) graphics.draw_block(block, surface);
                return;
            default: fill(graphics.quads(1, plain.texture), place(60), place(40), place(40), place(40), colour(), spot);
        }
    }

    void change_target() {
        const int surface = any_surface();
        if (targets.size() < 4 && dice.below(2)) {
            graphics.set_target(surface);
            targets.push_back(surface);
        } else if (graphics.reset_target()) {
            targets.pop_back();
        }
    }

    void change_surface() {
        int& surface = any_surface();
        if (is_target(surface)) return;
        if (dice.below(3) == 0) return graphics.resize_surface(surface, 8 << number(3), 8 << number(3));
        if (surface == other) other = 0;
        graphics.remove_texture(surface);
        surface = new_surface();
    }

    void copy() {
        const int to = any_surface(), from = any_surface();
        if (to == from) return;
        const int x = number(graphics.width(from)), y = number(graphics.height(from));
        const Area part{x, y, 1 + number(graphics.width(from) - x), 1 + number(graphics.height(from) - y)};
        graphics.copy(to, number(20) - 5, number(20) - 5, from, part);
    }

    void change_view() {
        Area port{0, 0, 8 << number(3), 8 << number(3)};  // often the same as that of a whole surface
        if (dice.below(2)) port = {number(20), number(20), 8 + number(40), 8 + number(40)};
        graphics.set_view(place(20), place(20), 8 + place(80), 8 + place(60), port);
    }

    void change_state() {
        switch (number(8)) {
            case 0: return change_view();
            case 1: return graphics.set_blend_mode(number(4));
            case 2: return graphics.set_blending(dice.below(3) > 0);
            case 3: return graphics.set_colour_writes(dice.below(4) > 0, dice.below(4) > 0, dice.below(4) > 0, dice.below(4) > 0);
            case 4: return graphics.set_filter(dice.below(2));
            case 5: return graphics.set_matrix(Graphics::kWorld, build_matrix(place(9), place(9), 0, 0, 0, 0, 1 + place(2), 1, 1));
            case 6: return graphics.set_shader(-1);
            default:
                set_uniforms(place(3) / 2, place(3) / 2, 1, number(3));
                other = any_surface();
                graphics.set_stage(1, other, static_cast<uint32_t>(number(4)));
        }
    }

    void step() {
        const int what = number(20);
        if (what < 3) change_target();
        else if (what < 4) change_surface();
        else if (what < 5) copy();
        else if (what < 6) graphics.clear(colour());
        else if (what < 10) change_state();
        else draw();
    }
};

std::vector<uint32_t> draw(Graphics& graphics, uint32_t seed, bool one_by_one) {
    Scene scene{graphics, {seed}};
    scene.begin();
    for (int i = 0; i < 150; i++) {
        scene.step();
        if (!one_by_one) continue;
        graphics.suspend();
        graphics.resume();
    }
    return scene.end();
}

}  // namespace

int main(int count, char** words) {
    const int first = count > 2 ? std::atoi(words[1]) : 1, last = count > 2 ? std::atoi(words[2]) : 60;
    if (!test::open_context(kWindowWidth, kWindowHeight)) return 1;
    Graphics graphics;
    std::string error;
    if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
    graphics.set_window(kWindowWidth, kWindowHeight);
    graphics.add_shader("mixed", kVertexShader, kFragmentShader);
    Failures failures;
    failures.check(graphics.shader_works(0), "the shader of this test");
    for (int number = first; number <= last; number++) {
        const uint32_t seed = static_cast<uint32_t>(number) * 7919;
        failures.check(draw(graphics, seed, false) == draw(graphics, seed, true), "scene " + std::to_string(number));
    }
    graphics.stop();
    test::close_context();
    printf("%s, %d wrong\n", failures.count ? "FAILED" : "good", failures.count);
    return failures.count ? 1 : 0;
}
