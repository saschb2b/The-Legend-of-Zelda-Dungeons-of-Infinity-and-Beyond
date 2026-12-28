// Tries the lower half of the drawing: textures, surfaces, copies, blocks, matrices, and the order in which things are sent.
#include "draw/graphics.h"

#include <cstdio>
#include <string>
#include <vector>

#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr uint32_t kRed = 0xff0000ff, kGreen = 0xff00ff00, kBlue = 0xffff0000, kWhite = 0xffffffff, kBlack = 0xff000000;
constexpr int kWindowWidth = 64, kWindowHeight = 48;

struct Tester {
    Graphics graphics;
    Failures failures;

    // The colours of a whole surface, or of the window for 0.
    std::vector<uint32_t> pixels(int surface) {
        const int width = surface ? graphics.width(surface) : kWindowWidth;
        const int height = surface ? graphics.height(surface) : kWindowHeight;
        std::vector<uint32_t> result(static_cast<size_t>(width * height));
        graphics.read(surface, {0, 0, width, height}, reinterpret_cast<uint8_t*>(result.data()));
        return result;
    }

    void box(float left, float top, float right, float bottom, uint32_t colour) {
        const Graphics::Plain plain = graphics.plain();
        Vertex* corner = graphics.quads(1, plain.texture);
        corner[0] = {left, top, colour, plain.u, plain.v};
        corner[1] = {right, top, colour, plain.u, plain.v};
        corner[2] = {right, bottom, colour, plain.u, plain.v};
        corner[3] = {left, bottom, colour, plain.u, plain.v};
    }

    void picture(int texture, float x, float y, uint32_t colour = kWhite) {
        const float right = x + static_cast<float>(graphics.width(texture)), bottom = y + static_cast<float>(graphics.height(texture));
        Vertex* corner = graphics.quads(1, texture);
        corner[0] = {x, y, colour, 0, 0};
        corner[1] = {right, y, colour, 1, 0};
        corner[2] = {right, bottom, colour, 1, 1};
        corner[3] = {x, bottom, colour, 0, 1};
    }

    // Whether a surface shows the rectangle in one colour and everything else in another.
    void expect(int surface, const Area& inside, uint32_t colour, uint32_t around, const char* what) {
        const std::vector<uint32_t> all = pixels(surface);
        const int width = surface ? graphics.width(surface) : kWindowWidth;
        for (int i = 0; i < static_cast<int>(all.size()); i++) {
            const int x = i % width, y = i / width;
            const bool in = x >= inside.x && x < inside.x + inside.width && y >= inside.y && y < inside.y + inside.height;
            if (all[static_cast<size_t>(i)] == (in ? colour : around)) continue;
            char text[200];
            snprintf(text, sizeof text, "%s: %08x at %d,%d", what, all[static_cast<size_t>(i)], x, y);
            failures.check(false, text);
            return;
        }
    }

    void surfaces();
    void bright();
    void window();
    void order();
    void many();
    void blocks();
    void other_code();
    void state();
    void matrices();
    void translating();
};

void Tester::surfaces() {
    const int one = graphics.add_surface(20, 10);
    expect(one, {}, 0, 0, "a new surface is empty");
    graphics.set_target(one);
    graphics.clear(kBlue);
    box(2, 3, 5, 7, kRed);
    graphics.reset_target();
    expect(one, {2, 3, 3, 4}, kRed, kBlue, "a box on a surface");

    const int two = graphics.add_surface(30, 30);
    graphics.copy(two, 4, 5, one, {2, 3, 3, 4});
    expect(two, {4, 5, 3, 4}, kRed, 0, "a copied part");
    failures.check(graphics.target() == 0, "copying leaves the target");

    graphics.resize_surface(two, 8, 9);
    failures.check(graphics.width(two) == 8 && graphics.height(two) == 9, "the new size");
    expect(two, {}, 0, 0, "a resized surface is empty");

    // A slide sets the outside limit. A new view or a narrower clip cannot paint the other room.
    graphics.set_target(one);
    graphics.clear(kBlue);
    graphics.limit_view({0, 0, 10, 10});
    graphics.set_view(0, 0, 20, 10, {0, 0, 20, 10});
    box(0, 0, 20, 10, kRed);
    graphics.set_clip({12, 0, 5, 5});
    box(0, 0, 20, 10, kGreen);
    graphics.set_target(two);
    box(0, 0, 8, 9, kWhite);
    graphics.reset_target();
    graphics.set_clip({});
    box(0, 0, 20, 10, kRed);
    graphics.limit_view({});
    graphics.reset_target();
    expect(one, {0, 0, 10, 10}, kRed, kBlue, "each room on its side of the wall");
    expect(two, {}, 0, kWhite, "the wall only divides the one target");

    // A removed surface has no number any more, but what was drawn with it stays.
    const int three = graphics.add_surface(10, 10);
    graphics.set_target(three);
    graphics.clear(kGreen);
    failures.check(!graphics.set_target(12345), "a surface that does not exist");
    graphics.remove_texture(three);
    failures.check(graphics.is_surface(three), "a target cannot be removed");
    graphics.reset_target();
    graphics.set_target(one);
    graphics.clear(kBlue);
    picture(three, 1, 1);
    graphics.reset_target();
    graphics.remove_texture(three);
    failures.check(!graphics.is_surface(three) && graphics.width(three) == 0, "a removed surface is gone");
    const int four = graphics.add_surface(10, 10);
    failures.check(four != three && four > 0, "a new surface has a new number");
    expect(four, {}, 0, 0, "a surface that is used again is empty");
    expect(one, {1, 1, 10, 9}, kGreen, kBlue, "drawn with a removed surface");
    graphics.remove_texture(one);
    graphics.remove_texture(two);
    graphics.remove_texture(four);
    graphics.remove_texture(four);
    graphics.submit();

    // Two bytes a pixel are enough for full colours, and nothing shows through.
    const int small = graphics.add_small_surface(10, 10);
    const std::vector<uint16_t> green(6, 63 << 5);
    const int stamp = graphics.add_small_texture(3, 2, green.data());
    graphics.set_target(small);
    graphics.clear(kBlue);
    picture(stamp, 4, 5);
    graphics.reset_target();
    expect(small, {4, 5, 3, 2}, kGreen, kBlue, "a small picture on a small surface");
    graphics.remove_texture(small);
    graphics.submit();
    const int large = graphics.add_surface(10, 10);
    expect(large, {}, 0, 0, "that is not used again for one with all colours");
    // A large one comes in strips.
    const std::vector<uint32_t> blue(6, kBlue);
    const int strips = graphics.add_empty_texture(3, 4, false), small_strips = graphics.add_empty_texture(3, 2, true);
    graphics.fill_texture(strips, 0, 2, blue.data());
    graphics.fill_texture(strips, 2, 2, std::vector<uint32_t>(6, kRed).data());
    graphics.fill_texture(strips, 3, 2, blue.data());  // more than there is
    graphics.fill_texture(small_strips, 1, 1, green.data());
    graphics.fill_texture(small_strips, 0, 1, green.data());
    graphics.set_target(large);
    graphics.clear(kRed);
    picture(strips, 1, 1);
    graphics.reset_target();
    expect(large, {1, 1, 3, 2}, kBlue, kRed, "a picture that came in strips");
    graphics.set_target(large);
    graphics.clear(kRed);
    picture(small_strips, 1, 1);
    graphics.reset_target();
    expect(large, {1, 1, 3, 2}, kGreen, kRed, "and a small one");
    for (const int texture : {strips, small_strips}) graphics.remove_texture(texture);
    graphics.remove_texture(large);
    graphics.remove_texture(stamp);
    graphics.submit();
}

// For a display with HDR: there is room above white.
void Tester::bright() {
    const int surface = graphics.add_surface(8, 8), kept = graphics.add_surface(8, 8);
    const auto draw = [&](int to) {
        graphics.set_target(to);
        graphics.clear(kBlack);
        graphics.set_blend_factors(2, 2, 2, 2);
        for (int i = 0; i < 3; i++) box(2, 2, 6, 6, 0xff0080ff);  // red three times, and green to one and a half
        graphics.set_blend_factors(1, 6, 1, 2);
        box(0, 0, 8, 8, 0x80000000);  // half of it is left
        graphics.set_blend_mode(0);
        graphics.reset_target();
    };
    draw(surface);
    expect(surface, {2, 2, 4, 4}, 0xff007f7f, kBlack, "white is the most that a surface holds");
    graphics.set_bright(surface, true);
    failures.check(graphics.is_bright(surface) && !graphics.is_bright(kept) && !graphics.is_bright(0), "one with room above that");
    expect(surface, {}, 0, 0, "is empty at first");
    draw(surface);
    expect(surface, {2, 2, 4, 4}, 0xff00bfff, kBlack, "what goes on above white is still there when half of it is taken away, and white when somebody reads it");
    graphics.set_bright(kept, true);
    graphics.copy(kept, 0, 0, surface, {0, 0, 8, 8});
    graphics.set_target(kept);
    graphics.set_blend_factors(1, 6, 1, 2);
    box(0, 0, 8, 8, 0x80000000);
    graphics.set_blend_mode(0);
    graphics.reset_target();
    expect(kept, {2, 2, 4, 4}, 0xff005fbe, kBlack, "and in a copy");
    graphics.set_bright(surface, false);
    draw(surface);
    expect(surface, {2, 2, 4, 4}, 0xff007f7f, kBlack, "without that room it is as before");
    graphics.set_bright(0, true);
    graphics.set_bright(12345, true);
    graphics.remove_texture(kept);
    graphics.submit();
    const int next = graphics.add_surface(8, 8);
    failures.check(!graphics.is_bright(next), "nobody else gets it for an ordinary surface");
    graphics.remove_texture(next);
    graphics.remove_texture(surface);
}

void Tester::window() {
    graphics.clear(kGreen);
    box(1, 2, 11, 5, kRed);
    expect(0, {1, 2, 10, 3}, kRed, kGreen, "the window");
    graphics.clear(kGreen);
    graphics.set_matrix(Graphics::kWorld, build_matrix(5, 5, 0, 0, 0, 0, 1, 1, 1));  // that a script has left behind
    graphics.set_view(100, 200, 16, 12, {8, 4, 32, 24});
    graphics.clear(kBlue);
    expect(0, {8, 4, 32, 24}, kBlue, kGreen, "clearing only fills the port");
    box(0, 0, 1000, 1000, kRed);
    expect(0, {8, 4, 32, 24}, kRed, kGreen, "nothing is drawn outside of the port");
    graphics.clear(kBlue);
    box(101, 202, 103, 203, kWhite);
    const std::vector<uint32_t> all = pixels(0);
    failures.check(all[kWindowWidth * (4 + 4) + 8 + 2] == kWhite && all[kWindowWidth * (4 + 5) + 8 + 5] == kWhite, "a view that enlarges");
    failures.check(all[kWindowWidth * (4 + 3) + 8 + 2] == kBlue && all[kWindowWidth * (4 + 6) + 8 + 5] == kBlue, "and its borders");

    // A surface in between brings its own view.
    const int surface = graphics.add_surface(4, 4);
    graphics.set_target(surface);
    box(0, 0, 4, 4, kRed);
    graphics.reset_target();
    box(100, 200, 200, 300, kGreen);
    expect(0, {8, 4, 32, 24}, kGreen, kGreen, "the view comes back");
    expect(surface, {}, 0, kRed, "the surface in between");
    graphics.remove_texture(surface);

    // OpenGL counts the rows of the window from below, so the same port lies elsewhere there than on a surface.
    graphics.set_view(0, 0, 5, 5, {0, 0, 5, 5});
    box(0, 0, 5, 5, kRed);
    graphics.submit();
    const int same = graphics.add_surface(5, 5);
    graphics.set_target(same);
    box(0, 0, 5, 5, kGreen);
    graphics.set_view(0, 0, 5, 5, {0, 0, 5, 5});
    box(0, 0, 1, 1, kBlue);
    graphics.reset_target();
    expect(same, {0, 0, 1, 1}, kBlue, kGreen, "a surface with the port of the window");
    graphics.remove_texture(same);
    box(0, 0, 5, 5, kRed);
    graphics.submit();
    graphics.set_window(kWindowWidth, kWindowHeight - 8);
    graphics.set_view(0, 0, 5, 5, {0, 0, 5, 5});
    box(0, 0, 5, 5, kBlue);
    uint32_t pixel = 0;
    graphics.read(0, {2, 2, 1, 1}, reinterpret_cast<uint8_t*>(&pixel));
    failures.check(pixel == kBlue, "a window that gets another height");
    graphics.set_window(kWindowWidth, kWindowHeight);
    graphics.set_view(0, 0, kWindowWidth, kWindowHeight, {0, 0, kWindowWidth, kWindowHeight});
}

// Something small that is painted in between must not make OpenGL leave the big picture and come back.
void Tester::order() {
    const int big = graphics.add_surface(32, 32), small = graphics.add_surface(8, 8), other = graphics.add_surface(8, 8);
    for (const int target : {big, 0}) {
        graphics.submit();
        test::forget_calls();
        graphics.set_target(target);  // does nothing for the window
        graphics.clear(kBlue);
        for (int i = 0; i < 3; i++) {
            box(0, 0, 4, 4, kGreen);
            graphics.set_target(small);
            graphics.clear(kRed);
            graphics.reset_target();
        }
        picture(small, 10, 10);
        if (target) graphics.reset_target();
        graphics.submit();
        failures.check(test::calls["BindFramebuffer"] == 2, "painting in between is done first");
        failures.check(pixels(target)[static_cast<size_t>(target ? 32 : kWindowWidth) * 10 + 10] == kRed, "and is used afterwards");
    }

    // But a surface that shows the big picture has to wait for it, and one that changes after it was used is painted twice.
    graphics.set_target(big);
    graphics.clear(kGreen);
    graphics.set_target(small);
    picture(big, 0, 0);
    graphics.reset_target();
    graphics.clear(kBlue);
    picture(small, 0, 0);
    graphics.set_target(small);
    graphics.clear(kRed);
    graphics.reset_target();
    picture(small, 16, 0);
    graphics.set_target(other);
    picture(small, 0, 0);
    graphics.reset_target();
    graphics.reset_target();
    const std::vector<uint32_t> all = pixels(big);
    failures.check(all[0] == kGreen && all[16] == kRed && all[31] == kBlue, "each time with what it had then");
    expect(other, {}, 0, kRed, "the last one");

    // Whoever reads what the last picture has left does not interrupt this one.
    graphics.set_target(big);
    graphics.clear(kGreen);
    uint32_t pixel = 0;
    graphics.read_sent(small, {0, 0, 1, 1}, reinterpret_cast<uint8_t*>(&pixel));
    graphics.set_target(small);
    graphics.clear(kBlue);
    graphics.reset_target();
    box(0, 0, 4, 4, kRed);
    graphics.reset_target();
    test::forget_calls();
    graphics.submit();
    failures.check(pixel == kRed && test::calls["BindFramebuffer"] == 2, "reading what is there from before");

    // Nor does a picture in between that shows many others.
    std::vector<int> small_ones;
    for (int i = 0; i < 16; i++) {
        small_ones.push_back(graphics.add_surface(2, 2));
        graphics.set_target(small_ones.back());
        graphics.clear(kRed);
        graphics.reset_target();
    }
    graphics.submit();
    test::forget_calls();
    graphics.set_target(big);
    graphics.clear(kGreen);
    graphics.set_target(small);
    for (int i = 0; i < 16; i++) picture(small_ones[static_cast<size_t>(i)], static_cast<float>(i % 4 * 2), static_cast<float>(i / 4 * 2));
    graphics.reset_target();
    picture(small, 0, 0);
    graphics.reset_target();
    graphics.submit();
    failures.check(test::calls["BindFramebuffer"] == 2, "a picture that shows many others");
    expect(big, {0, 0, 8, 8}, kRed, kGreen, "and all of these");
    for (const int surface : small_ones) graphics.remove_texture(surface);

    // The finished picture is cleared first and drawn last. The canvas that it is drawn from shows many others, as that of a room does.
    std::vector<int> shown(20);
    for (int& surface : shown) surface = graphics.add_surface(8, 8);
    graphics.clear(kRed);
    graphics.submit();
    test::forget_calls();
    graphics.set_target(other);
    graphics.clear(kBlue);
    graphics.set_target(big);
    for (const int surface : shown) picture(surface, 0, 0);
    graphics.reset_target();
    picture(big, 0, 0);
    graphics.reset_target();
    graphics.submit();
    failures.check(test::calls["BindFramebuffer"] == 2, "a canvas that shows many others is ready before the first thing that is drawn from it");
    for (const int surface : shown) graphics.remove_texture(surface);
    for (const int surface : {big, small, other}) graphics.remove_texture(surface);
}

void Tester::many() {
    const int surface = graphics.add_surface(300, 300);
    graphics.set_target(surface);
    for (int i = 0; i < 90000; i++) {
        const float x = static_cast<float>(i % 300), y = static_cast<float>(i / 300);
        box(x, y, x + 1, y + 1, 0xff000000u | static_cast<uint32_t>(i));
        if (i % 1000 == 0) {  // Lines in between, which need no multiple of 4
            Vertex* line = graphics.lines(1, graphics.plain().texture);
            line[0] = {-5, -5, kWhite, 0.5f, 0.5f};
            line[1] = {-9, -5, kWhite, 0.5f, 0.5f};
        }
    }
    graphics.reset_target();
    const std::vector<uint32_t> all = pixels(surface);
    int wrong = 0;
    for (uint32_t i = 0; i < 90000; i++) wrong += all[i] != (0xff000000u | i);
    failures.check(wrong == 0, "90000 boxes, wrong ones: " + std::to_string(wrong));
    graphics.remove_texture(surface);
}

void Tester::blocks() {
    const int surface = graphics.add_surface(20, 20), block = graphics.add_block();
    const Graphics::Plain plain = graphics.plain();
    const auto fill = [&](float x, uint32_t colour) {
        const Vertex corners[4] = {{x, 1, colour, plain.u, plain.v}, {x + 2, 1, colour, plain.u, plain.v},
                                   {x + 2, 3, colour, plain.u, plain.v}, {x, 3, colour, plain.u, plain.v}};
        graphics.fill_block(block, corners, 1);
    };
    fill(1, kRed);
    graphics.set_target(surface);
    graphics.clear(kBlue);
    graphics.draw_block(block, plain.texture);
    fill(5, kGreen);
    graphics.draw_block(block, plain.texture);
    graphics.draw_block(block, plain.texture);
    graphics.reset_target();
    const std::vector<uint32_t> all = pixels(surface);
    failures.check(all[21] == kRed && all[20 + 5] == kGreen && all[0] == kBlue, "a block that is filled again");
    graphics.remove_block(block);
    graphics.remove_block(block);
    graphics.draw_block(block, plain.texture);
    graphics.remove_texture(surface);
}

void Tester::other_code() {
    const int surface = graphics.add_surface(8, 8);
    graphics.set_target(surface);
    box(0, 0, 8, 8, kRed);
    graphics.suspend();
    // The other code finds the target bound and no arrays of vertices, and leaves things in disorder.
    OpenGL gl;
    gl.load(test::find);
    const auto ask = reinterpret_cast<void (*)(uint32_t, uint32_t, int*)>(test::find_function("glGetVertexAttribiv"));
    for (uint32_t place = 0; place < 8; place++) {
        constexpr uint32_t kEnabled = 0x8622;
        int enabled = 1;
        ask(place, kEnabled, &enabled);
        failures.check(!enabled, "an array of vertices that is still on: " + std::to_string(place));
    }
    gl.BlendEquation(gl::kReverseSubtract);
    gl.Enable(gl::kScissorTest);
    gl.Scissor(0, 0, 4, 4);
    gl.ClearColor(0, 1, 0, 1);
    gl.Clear(gl::kColourBuffer);
    gl.ColorMask(0, 0, 0, 0);
    gl.Viewport(0, 0, 1, 1);
    gl.BindTexture(gl::kTexture2D, 0);
    gl.BindFramebuffer(gl::kFramebuffer, 0);
    graphics.resume();
    box(7, 7, 8, 8, kBlue);
    graphics.reset_target();
    const std::vector<uint32_t> all = pixels(surface);
    failures.check(all[0] == kGreen && all[4] == kRed && all[63] == kBlue && all[62] == kRed, "other code in between");
    graphics.remove_texture(surface);
}

void Tester::state() {
    const int surface = graphics.add_surface(4, 1);
    const auto after = [&](auto set) {
        graphics.set_target(surface);
        graphics.clear(0x80404040);
        set();
        box(0, 0, 4, 1, 0x80ff8000);
        graphics.set_blending(true);
        graphics.set_blend_mode(0);
        graphics.set_colour_writes(true, true, true, true);
        graphics.reset_target();
        return pixels(surface)[0];
    };
    const auto near = [&](uint32_t colour, uint32_t wanted, const char* what) {
        bool good = true;
        for (int shift = 0; shift < 32; shift += 8) good = good && std::abs(static_cast<int>(colour >> shift & 255) - static_cast<int>(wanted >> shift & 255)) <= 1;
        char text[100];
        snprintf(text, sizeof text, "%s: %08x instead of %08x", what, colour, wanted);
        failures.check(good, text);
    };
    near(after([] {}), 0x80a06020, "normal blending");
    near(after([&] { graphics.set_blend_mode(1); }), 0xc0c08040, "adding");
    near(after([&] { graphics.set_blending(false); }), 0x80ff8000, "no blending");
    near(after([&] { graphics.set_colour_writes(true, false, false, true); }), 0x80404020, "only red and alpha");
    graphics.remove_texture(surface);
}

void Tester::matrices() {
    // Recorded in GameMaker's player: language/math, "matrix".
    const float built[16] = {0x1.afde58p-1f, -0x1.ac7436p-1f, 0x1.02ae4ep+0f, 0, 0x1.f838b8p-2f, 0x1.b4ab2ep+0f, -0x1.0ab93ep-1f, 0,
                             -0x1.b78588p-3f, 0x1.3fd2p-1f, 0x1.635c26p+1f, 0, 1, 2, 3, 1};
    const float multiplied[16] = {0x1.bb67aep+0f, -1, 0, 0, 1, 0x1.bb67aep+0f, 0, 0, 0, 0, 2, 0, 6, 9, 12, 1};
    const Matrix one = build_matrix(1, 2, 3, 10, 20, 30, 1, 2, 3);
    const Matrix two = build_matrix(1, 2, 3, 0, 0, 30, 1, 1, 1) * build_matrix(4, 5, 6, 0, 0, 0, 2, 2, 2);
    for (int i = 0; i < 16; i++) failures.check(one.at[i] == built[i] && two.at[i] == multiplied[i], "matrix, place " + std::to_string(i));
}

// A shader can be prepared between the pictures, in parts. Who uses it earlier is told by its name.
void Tester::translating() {
    const char* const corners = "attribute vec3 in_Position; uniform mat4 gm_Matrices[5]; void main() { gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0); }";
    const char* const first = "precision mediump float; uniform vec4 Colour; void main() { gl_FragColor = Colour; }";
    const int early = graphics.add_shader("early", corners, first), late = graphics.add_shader("late", corners, first);
    const int broken = graphics.add_shader("broken", corners, "void main() { this is no shader }"), variant = graphics.add_variant(late, "variant", corners, first);
    const auto prepare = [&](int shader) {
        int parts = 0;
        constexpr int kMany = 1000000;  // the system may translate it on the side
        for (int i = 0; i < kMany && !graphics.is_prepared(shader); i++) parts += graphics.prepare_shader(shader);
        return parts;
    };
    const auto shows = [&](int shader, uint32_t colour, const char* what, bool sets = true) {
        const int surface = graphics.add_surface(4, 4);
        graphics.set_target(surface);
        graphics.set_shader(shader);
        const float red[4] = {1, 0, 0, 1};
        if (sets) graphics.set_uniform(graphics.find_uniform(shader, "Colour"), red, 4);
        box(0, 0, 4, 4, kBlue);
        graphics.set_shader(-1);
        graphics.reset_target();
        expect(surface, {0, 0, 4, 4}, colour, 0, what);
        graphics.remove_texture(surface);
    };
    failures.check(!graphics.is_prepared(early) && graphics.is_prepared(-1), "a new shader is not prepared");
    failures.check(prepare(early) > 1, "it is prepared in more than one part");
    failures.check(!graphics.prepare_shader(early), "and once is enough");
    shows(early, kRed, "a shader that was prepared draws");
    shows(early, kRed, "it keeps the values of its uniforms", false);
    graphics.clear_uniforms(early);
    shows(early, 0, "until somebody clears them", false);
    failures.check(graphics.late_shaders().empty(), "nobody had to wait for it");
    prepare(broken);
    failures.check(!graphics.shader_works(broken), "a shader with a mistake does not work");
    std::string textures = "precision mediump float; ", sum = "vec4(0.0)";
    for (int i = 0; i < 9; i++) {
        const std::string name = "Texture" + std::to_string(i);
        textures += "uniform sampler2D " + name + "; ";
        sum += " + texture2D(" + name + ", vec2(0.5))";
    }
    const std::string many = textures + "void main() { gl_FragColor = " + sum + "; }";
    const int greedy = graphics.add_shader("greedy", corners, many);
    prepare(greedy);
    failures.check(!graphics.shader_works(greedy), "nor does one with more textures than every system has, although this one has them");
    failures.check(graphics.late_shaders().empty(), "nor for one that does not work");
    shows(late, kRed, "a shader that nobody has prepared draws, too");
    failures.check(graphics.late_shaders().size() == 1 && graphics.late_shaders()[0] == "late", "but somebody had to wait for it");
    failures.check(prepare(variant) > 1 && graphics.shader_works(variant), "a variant of a shader is prepared like that one");
    failures.check(graphics.find_shaders("la") == std::vector<int>{late}, "shaders are found by how their names begin");
    const char* const least = "attribute vec3 in_Position; uniform mat4 ToScreen; void main() { gl_Position = ToScreen * vec4(in_Position, 1.0); }";
    shows(graphics.add_shader("with one matrix", least, first), kRed, "a shader may ask for the last matrix alone");
}

constexpr const char* corners = "attribute vec3 in_Position; uniform mat4 gm_Matrices[5]; void main() { gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0); }";
constexpr const char* inside = "precision mediump float; uniform vec4 Colour; void main() { gl_FragColor = Colour; }";

// What one start has translated the next one takes as it is. If the driver does not want it any more, it is translated again.
void keeping(Failures& failures) {
    std::vector<uint8_t> file;
    int parts[4] = {};
    for (const int start : {0, 1, 2, 3}) {
        Tester tester;
        std::string error;
        failures.check(tester.graphics.start(test::find, error), "a new start");
        tester.graphics.set_window(kWindowWidth, kWindowHeight);
        if (tester.graphics.keep_programs(file, start == 3 ? "another version" : "a version", true) != Graphics::Keeping::kHere) return void(printf("this system gives no programs out\n"));
        const int shader = tester.graphics.add_shader("kept", corners, inside);
        test::forget_calls();
        while (!tester.graphics.is_prepared(shader)) tester.graphics.prepare_shader(shader);
        parts[start] = test::calls["CompileShader"];
        tester.graphics.set_shader(shader);
        const float red[4] = {1, 0, 0, 1};
        tester.graphics.set_uniform(tester.graphics.find_uniform(shader, "Colour"), red, 4);
        tester.box(0, 0, kWindowWidth, kWindowHeight, kBlue);
        tester.expect(0, {0, 0, kWindowWidth, kWindowHeight}, kRed, 0, "a shader that was kept draws");
        const std::vector<uint8_t>* const news = tester.graphics.programs_to_keep();
        failures.check(news && (start != 1 || *news == file), "all of it is written again, because the file is gone when it has been read, start " + std::to_string(start));
        if (news) file = *news;
        failures.check(!tester.graphics.programs_to_keep(), "but only once");
        tester.graphics.stop();
        failures.count += tester.failures.count;
        if (start == 1) {  // Something else in the place of the program, with the right sum
            const std::string text(file.begin(), file.end());
            const size_t first = text.find('\n') + 1, end = text.find('\n', first), head = end + 2;
            KeptPrograms other;
            other.open({}, text.substr(first, end - first));
            const Bytes entry{file.data() + head, file.size() - head};
            const std::vector<uint8_t> nonsense(500, 77);
            other.add(static_cast<uint64_t>(entry.i64(0)), entry.u32(8), {nonsense.data(), nonsense.size()});
            file = other.take();
        }
    }
    failures.check(parts[0] == 2 && parts[1] == 0, "the second start translates nothing");
    failures.check(parts[2] == 2, "what the driver refuses is translated again");
    failures.check(parts[3] == 2, "and so is everything for another version of ours");
}

// What somebody else has translated in the same context (app/head_start.h) the game takes as it is, and nothing is left of the rest.
void taking_over(Failures& failures) {
    Graphics early;
    std::string error;
    failures.check(early.start(test::find, error), "somebody else begins");
    const std::string white = "precision mediump float; void main() { gl_FragColor = vec4(1.0); }", black = "precision mediump float; void main() { gl_FragColor = vec4(0.0); }";
    const int first = early.add_shader("kept", corners, inside), begun = early.add_shader("begun", corners, white), never = early.add_shader("never", corners, black);
    while (!early.is_prepared(first)) early.prepare_shader(first);
    early.prepare_shader(begun);
    while (early.finish_shaders()) {}
    failures.check(early.is_prepared(begun) && !early.is_prepared(never), "what has begun comes to its end, and nothing else begins");

    Tester tester;
    failures.check(tester.graphics.start(test::find, error), "the game begins");
    tester.graphics.set_window(kWindowWidth, kWindowHeight);
    tester.graphics.take_over(early);
    early.stop();
    const int shader = tester.graphics.add_shader("kept", corners, inside);
    test::forget_calls();
    tester.graphics.prepare_shader(shader);
    failures.check(tester.graphics.is_prepared(shader) && tester.graphics.was_kept(shader) && test::calls["CompileShader"] == 0, "it finds the same shader ready");
    tester.graphics.set_shader(shader);
    const float red[4] = {1, 0, 0, 1};
    tester.graphics.set_uniform(tester.graphics.find_uniform(shader, "Colour"), red, 4);
    tester.box(0, 0, kWindowWidth, kWindowHeight, kBlue);
    tester.expect(0, {0, 0, kWindowWidth, kWindowHeight}, kRed, 0, "a shader of somebody else draws");
    test::forget_calls();
    tester.graphics.forget_programs();
    failures.check(test::calls["DeleteProgram"] == 1, "the one that nobody has asked for is gone: " + std::to_string(test::calls["DeleteProgram"]));
    failures.check(!tester.graphics.programs_to_keep(), "and nothing is kept for the next start because of them");
    tester.graphics.stop();
    failures.count += tester.failures.count;
}

}  // namespace

int main() {
    if (!test::open_context(kWindowWidth, kWindowHeight)) return 1;
    Tester tester;
    std::string error;
    if (!tester.graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
    tester.graphics.set_window(kWindowWidth, kWindowHeight);
    tester.surfaces();
    tester.bright();
    tester.window();
    tester.order();
    tester.many();
    tester.blocks();
    tester.other_code();
    tester.state();
    tester.matrices();
    tester.translating();
    tester.graphics.stop();
    keeping(tester.failures);
    taking_over(tester.failures);
    test::close_context();
    printf("%s, %d wrong\n", tester.failures.count ? "FAILED" : "good", tester.failures.count);
    return tester.failures.count ? 1 : 0;
}
