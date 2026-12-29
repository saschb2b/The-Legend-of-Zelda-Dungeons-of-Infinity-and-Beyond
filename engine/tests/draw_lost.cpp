// Takes the OpenGL context away and goes on in a new one, twice: everything has to look as before, under the same numbers.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

void BEYOND_GL_CALL no_answer(uint32_t, int*) {}
void* without_limit(const char* name) { return std::strcmp(name, "glGetIntegerv") == 0 ? reinterpret_cast<void*>(no_answer) : test::find(name); }

constexpr uint32_t kRed = 0xff0000ff, kGreen = 0xff00ff00, kBlue = 0xffff0000, kWhite = 0xffffffff;
constexpr int kWindow = 64, kSide = 8;

struct Tester {
    Graphics graphics;
    Failures failures;
    Pixels chequered{kSide, kSide, {}};
    int picture = 0, smaller = 0, small = 0, strips = 0, later = 0, block = 0, mesh = 0, net = 0, shader = 0, variant = 0, saved = 0;

    std::vector<uint32_t> pixels(int surface, int width, int height) {
        std::vector<uint32_t> result(static_cast<size_t>(width) * static_cast<size_t>(height));
        graphics.read(surface, {0, 0, width, height}, reinterpret_cast<uint8_t*>(result.data()));
        return result;
    }

    void draw(int texture, float x, float y, float size = kSide) {
        Vertex* corner = graphics.quads(1, texture);
        corner[0] = {x, y, kWhite, 0, 0};
        corner[1] = {x + size, y, kWhite, 1, 0};
        corner[2] = {x + size, y + size, kWhite, 1, 1};
        corner[3] = {x, y + size, kWhite, 0, 1};
    }

    // Everything there is, side by side
    std::vector<uint32_t> all() {
        graphics.clear(kBlue);
        graphics.set_filter(true);
        draw(smaller, 0, 0, 3);
        graphics.set_filter(false);
        int number = 1;
        for (const int texture : {picture, small, strips, later, saved}) draw(texture, static_cast<float>(10 * number++), 0);
        graphics.draw_block(block, picture);
        for (const int one : {shader, variant}) {
            graphics.set_shader(one);
            graphics.set_stage(graphics.find_sampler(one, "Other"), small, Graphics::kRepeated);
            draw(picture, one == shader ? 0.0f : 10.0f, 20);
            if (one == shader) graphics.draw_mesh(mesh, 1, 1, picture);
            else graphics.draw_mesh(net, 0, 4, picture);
        }
        graphics.set_shader(-1);
        return pixels(0, kWindow, kWindow);
    }

    void make() {
        std::vector<uint16_t> few;
        for (int i = 0; i < kSide * kSide; i++) {
            const uint32_t colour = (i + i / kSide) % 2 ? 0xff000000u | static_cast<uint32_t>(i * 4) << 8 : kRed;
            for (int shift = 0; shift < 32; shift += 8) chequered.rgba.push_back(static_cast<uint8_t>(colour >> shift));
            few.push_back(static_cast<uint16_t>(i << 5));
        }
        picture = graphics.add_texture(chequered);
        smaller = graphics.add_texture(chequered);
        graphics.add_smaller(smaller);
        small = graphics.add_small_texture(kSide, kSide, few.data());
        strips = graphics.add_empty_texture(kSide, kSide, false);
        graphics.fill_texture(strips, 0, 3, chequered.rgba.data());
        later = graphics.add_empty_texture(kSide, kSide, false, true);
        graphics.fill_texture(later, 0, kSide, chequered.rgba.data());

        const Vertex corners[4] = {{0, 10, kGreen, 0, 0}, {9, 10, kGreen, 1, 0}, {9, 19, kGreen, 1, 1}, {0, 19, kWhite, 0, 1}};
        block = graphics.add_block();
        graphics.fill_block(block, corners, 1);
        const auto corner = [](float x, float y) { return Corner{x, y, 0, kWhite, x / 64, y / 64}; };
        const Corner two[8] = {corner(0, 0), corner(64, 0), corner(64, 64), corner(0, 64), corner(20, 20), corner(30, 20), corner(30, 33), corner(20, 33)};
        mesh = graphics.add_mesh(two, 2);
        std::vector<Corner> four;  // side by side, so they have corners in common
        for (int i = 0; i < 4; i++) {
            const float x = 34 + static_cast<float>(i) * 7;
            for (const Corner& one : {corner(x, 40), corner(x + 7, 40), corner(x + 7, 55), corner(x, 55)}) four.push_back(one);
        }
        net = graphics.add_mesh(four.data(), 4);

        const char* const places = "attribute vec3 in_Position; attribute vec2 in_TextureCoord; uniform mat4 gm_Matrices[5]; varying vec2 place;"
                                   " void main() { place = in_TextureCoord; gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0); }";
        const char* const colours = "precision mediump float; varying vec2 place; uniform sampler2D gm_BaseTexture; uniform sampler2D Other; uniform float Unused;"
                                    " uniform vec4 Light[2]; void main() { gl_FragColor = Light[0] * texture2D(gm_BaseTexture, place) + Light[1] * texture2D(Other, place * 3.0); }";
        shader = graphics.add_shader("one", places, colours);
        variant = graphics.add_variant(shader, "variant", places, colours);
        const float light[8] = {1, 0.5f, 0.5f, 1, 0, 0.5f, 1, 0};
        graphics.set_shader(shader);
        graphics.set_uniform(graphics.find_uniform(shader, "Light"), light, 8);
        graphics.set_shader(variant);
        graphics.set_uniform(graphics.find_uniform(variant, "Light"), light + 4, 4);
        graphics.set_shader(-1);

        saved = graphics.add_surface(kSide, kSide);
        graphics.set_fate(saved, Graphics::Fate::kSaved);
        graphics.set_target(saved);
        graphics.clear(kGreen);
        draw(picture, 4, 4);
        graphics.reset_target();
        for (int again = 0; again < 2; again++) graphics.save_pictures(1);
    }

    // So often somebody waits for the graphics chip while everything goes to it in portions, and to read the picture
    int waits() {
        const int before = test::calls["ReadPixels"];
        graphics.hold_back();
        all();
        graphics.end_holding();
        return test::calls["ReadPixels"] - before;
    }

    bool renew(bool normal = false) {
        test::close_context();
        std::string error;
        if (!test::open_context(kWindow, kWindow, normal)) return false;
        // The first try may fail, and must not cost anything.
        failures.check(!graphics.renew(without_limit, error) && !error.empty() && graphics.largest_texture() > 0, "a driver that does not answer");
        return failures.check(graphics.renew(test::find, error), "a new context: " + error);
    }

    // What lies on canvases is gone, and whoever draws them asks.
    void lose_canvases() {
        const int kept = graphics.add_surface(5, 5), small_one = graphics.add_small_surface(5, 6), fine = graphics.add_surface(5, 7), gone = graphics.add_surface(9, 9);
        graphics.set_detail(fine, {2, 2});
        graphics.set_fate(gone, Graphics::Fate::kGone);
        failures.check(graphics.is_blank(kept) && graphics.is_blank(12345), "nobody has drawn on a new one, nor on one that does not exist");
        const auto paint = [&](uint32_t colour) {
            for (const int surface : {kept, small_one, fine, gone}) {
                if (!graphics.set_target(surface)) continue;
                graphics.clear(colour);
                graphics.reset_target();
            }
        };
        paint(kRed);
        failures.check(!graphics.is_blank(kept) && !graphics.is_blank(fine), "somebody has");
        const size_t surfaces = graphics.count_surfaces(), blocks = graphics.count_blocks();
        graphics.set_target(kept);  // and nobody has gone back
        if (!renew()) return;
        failures.check(graphics.target() == 0 && graphics.target_count() == 0, "a new context begins with the window");
        failures.check(graphics.count_surfaces() == surfaces - 1 && graphics.count_blocks() == blocks, "nothing is there twice");
        failures.check(!graphics.is_surface(gone) && graphics.width(gone) == 0, "a surface of the scripts is gone");
        for (const int surface : {kept, small_one, fine}) {
            failures.check(graphics.is_surface(surface) && graphics.is_blank(surface), "others are there with nothing on them");
            const uint32_t nothing = surface == small_one ? 0xff000000 : 0;
            failures.check(pixels(surface, graphics.width(surface), graphics.height(surface)) == std::vector<uint32_t>(static_cast<size_t>(5 * graphics.height(surface)), nothing), "nothing at all");
        }
        failures.check(graphics.detail(fine) == Graphics::Detail{2, 2}, "with as many pixels as before");
        paint(kGreen);
        failures.check(!graphics.is_blank(kept) && pixels(fine, 5, 7) == std::vector<uint32_t>(35, kGreen), "and somebody draws on them again");
        for (const int surface : {kept, small_one, fine}) graphics.remove_texture(surface);
    }

    // On Windows an ordinary OpenGL can follow an OpenGL ES, and the other way round (Window::make_context). Each takes back only what one of its own kind
    // has translated.
    void change_kind() {
        graphics.fill_texture(later, 0, kSide, chequered.rgba.data());
        const std::vector<uint32_t> before = all();
        const bool keeps = graphics.keep_programs({}, "a version", true) == Graphics::Keeping::kHere;
        if (!keeps) printf("this system gives no programs out\n");
        constexpr bool kNormal[] = {false, false, true, true, false}, kKept[] = {false, true, false, true, false};
        for (int i = 0; i < 5; i++) {
            const std::string name = "change " + std::to_string(i) + (kNormal[i] ? ", to an ordinary OpenGL" : ", to an OpenGL ES");
            if (!failures.check(renew(kNormal[i]), name)) return;
            graphics.fill_texture(later, 0, kSide, chequered.rgba.data());
            failures.check(all() == before, name + ": the same picture");
            if (keeps) failures.check(graphics.was_kept(shader) == kKept[i] && graphics.was_kept(variant) == kKept[i], name + ": whose shaders it takes back");
        }
    }
};

}  // namespace

int main() {
    if (!test::open_context(kWindow, kWindow)) return 1;
    Tester tester;
    Graphics& graphics = tester.graphics;
    Failures& failures = tester.failures;
    std::string error;
    graphics.keep_copies();
    if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
    graphics.set_window(kWindow, kWindow);
    tester.make();
    const std::vector<uint32_t> before = tester.all();
    failures.check(before == tester.all() && before[0] != kBlue, "the same picture twice");
    for (int loss = 0; loss < 2; loss++) {
        tester.lose_canvases();
        // Only who has said so has to make his picture once more.
        const std::vector<uint32_t> without = tester.all();
        std::vector<uint32_t> expected = before;
        for (size_t i = 0; i < expected.size(); i++) {
            const size_t x = i % kWindow, y = i / kWindow;
            if (x >= 40 && x < 40 + kSide && y < kSide) expected[i] = without[i];
        }
        failures.check(without == expected, "everything looks as before");
        failures.check(without != before, "but for the picture that comes again");
        graphics.fill_texture(tester.later, 0, kSide, tester.chequered.rgba.data());
        failures.check(tester.all() == before, "and that has come");
    }
    // The shaders of the last pictures are there before anybody draws with them.
    const size_t late = graphics.late_shaders().size();
    failures.check(tester.renew(), "a third context");
    int parts = 0;
    while (graphics.prepare_again()) parts++;
    failures.check(parts > 2 && graphics.is_prepared(tester.shader) && graphics.is_prepared(tester.variant), "shaders are prepared again");
    tester.all();
    failures.check(graphics.late_shaders().size() == late, "nobody waits for them");
    // But for those that nobody draws with any more. What a variant was made from always comes with it, so this one is the variant.
    failures.check(tester.renew(), "a fourth context");
    graphics.not_again({tester.variant, 12345});
    while (graphics.prepare_again()) {}
    failures.check(graphics.is_prepared(tester.shader) && !graphics.is_prepared(tester.variant), "one is left out");
    tester.all();
    failures.check(graphics.is_prepared(tester.variant), "and comes when somebody needs it after all");
    // It is waited for after each kind of drawing that it has never done, and behind a new context it has done none.
    tester.waits();
    const int usual = tester.waits();
    failures.check(tester.renew() && tester.waits() > usual, "a chip that has drawn nothing yet");
    // One that was half filled goes on.
    graphics.fill_texture(tester.strips, 3, kSide - 3, std::vector<uint32_t>(static_cast<size_t>(kSide * (kSide - 3)), kGreen).data());
    const std::vector<uint32_t> after = tester.all();
    failures.check(after[30] == before[30] && after[30 + 2 * kWindow] == before[30 + 2 * kWindow] && after[30 + 3 * kWindow] == kGreen, "a picture that comes in strips");
    // A copy in memory belongs to the old canvas, even when the new one has its place or its number.
    const int old = graphics.add_surface(7, 7), larger = graphics.add_surface(6, 6);
    for (const int surface : {old, larger}) {
        graphics.set_fate(surface, Graphics::Fate::kSaved);
        graphics.set_target(surface);
        graphics.clear(kRed);
        graphics.reset_target();
    }
    graphics.save_pictures(SIZE_MAX);
    graphics.remove_texture(old);
    const int fresh = graphics.add_surface(7, 7);
    graphics.set_fate(fresh, Graphics::Fate::kSaved);
    graphics.resize_surface(larger, 8, 8);
    if (tester.renew()) {
        failures.check(tester.pixels(fresh, 7, 7) == std::vector<uint32_t>(49), "a new canvas has no picture of the previous one");
        failures.check(tester.pixels(larger, 8, 8) == std::vector<uint32_t>(64), "a larger canvas has no picture of the smaller one");
    }
    tester.change_kind();
    graphics.stop();
    test::close_context();
    printf("%s, %d wrong\n", failures.count ? "FAILED" : "good", failures.count);
    return failures.count ? 1 : 0;
}
