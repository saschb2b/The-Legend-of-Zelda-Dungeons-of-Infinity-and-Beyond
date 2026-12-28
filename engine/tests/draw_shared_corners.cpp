// Tries which corners of a mesh go to the graphics processor once: every quad has to keep its four, and to look as it does alone.
#include "draw/shared_corners.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kSide = 64, kCells = 8;
constexpr size_t kOrder[] = {0, 1, 2, 3, 2, 0};
constexpr size_t kOneSided[] = {0, 1, 2, 2, 3, 0};  // both triangles go around the same way

struct Tester {
    Failures failures;
    uint32_t dice = 5;

    float throw_dice(int sides) {
        dice = dice * 1664525u + 1013904223u;
        return static_cast<float>(dice >> 8) / 16777216.0f * static_cast<float>(sides);
    }

    // A net whose knots lie anywhere, each in its own colour
    void add_net(std::vector<Corner>& to, int columns, int rows, float left, float top, float size) {
        std::vector<Corner> knots;
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) {
                const float x = left + (static_cast<float>(column) + throw_dice(1) * 0.6f) * size, y = top + (static_cast<float>(row) + throw_dice(1) * 0.6f) * size;
                knots.push_back({x, y, 0, 0xff000000u | static_cast<uint32_t>(throw_dice(1 << 24)), 0, 0});
            }
        }
        for (int row = 0; row < rows; row++) {
            for (int column = 0; column < columns; column++) {
                const size_t at = static_cast<size_t>(row * (columns + 1) + column), below = at + static_cast<size_t>(columns) + 1;
                for (const size_t knot : {at, at + 1, below + 1, below}) to.push_back(knots[knot]);
            }
        }
    }

    void add_card(std::vector<Corner>& to) {
        for (int i = 0; i < 4; i++) to.push_back({throw_dice(kSide), throw_dice(kSide), throw_dice(9), 0xffffffff, 0, 0});
    }

    // As a drawing of `stretch` quads at most finds them
    void compare(const std::vector<Corner>& all, size_t stretch, const std::string& what, bool one_sided = false) {
        const SharedCorners shared = share_corners(all.data(), all.size() / 4, stretch, one_sided);
        const size_t* const order = one_sided ? kOneSided : kOrder;
        if (!failures.check(shared.order.size() == all.size() / 4 * 6 && shared.firsts.size() == (all.size() / 4 + stretch - 1) / stretch, what + ": all quads are there")) return;
        bool same = true, near = true;
        for (size_t quad = 0; quad < all.size() / 4; quad++) {
            const uint32_t first = shared.firsts[quad / stretch];
            uint32_t least = 0xffffffff, most = 0;
            for (size_t i = 0; i < 6; i++) {
                const uint32_t number = first + shared.order[6 * quad + i];
                same = same && number < shared.corners.size() && std::memcmp(&shared.corners[number], &all[4 * quad + order[i]], sizeof(Corner)) == 0;
                least = std::min(least, number), most = std::max(most, number);
            }
            near = near && most - least <= kFarthestShared + 4;
        }
        failures.check(same, what + ": every quad has its corners");
        failures.check(near, what + ": none of them is far from the others");
    }
};

}  // namespace

int main() {
    Tester tester;
    Failures& failures = tester.failures;
    std::vector<Corner> plants;
    for (int plant = 0; plant < 300; plant++) {
        tester.add_net(plants, 6, 5, tester.throw_dice(kSide), tester.throw_dice(kSide), 4);
        if (plant % 3 == 0) tester.add_card(plants);
    }
    tester.compare(plants, 16384, "many nets");
    tester.compare(plants, 100, "many nets in many pieces");
    tester.compare(plants, 16384, "many nets that have one side", true);
    std::vector<Corner> floor;
    tester.add_net(floor, 700, 9, 0, 0, 1);  // whose rows are longer than what one looks back
    tester.compare(floor, 16384, "a wide net");
    const size_t knots = 300 * 42 + 100 * 4, sent = share_corners(plants.data(), plants.size() / 4, 16384).corners.size();
    failures.check(sent >= knots && sent <= knots + knots / 100, "hardly a knot is sent twice: " + std::to_string(sent));  // the few that were pushed out
    std::vector<Corner> cards;
    for (int card = 0; card < 5000; card++) tester.add_card(cards);
    for (const size_t count : {size_t{0}, size_t{1}, size_t{40}, size_t{5000}}) failures.check(share_corners(cards.data(), count, 16384).order.empty(), "what has nothing in common stays as it is");

    // The same picture as when every quad is a mesh of its own, all at once and a few at a time
    if (!test::open_context(kSide, kSide)) return 1;
    Graphics graphics;
    std::string error;
    if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
    graphics.set_window(kSide, kSide);
    const int shader = graphics.add_shader("corners",
        "attribute vec3 in_Position; attribute vec4 in_Colour; uniform mat4 gm_Matrices[5]; varying vec4 colour;"
        " void main() { colour = in_Colour; gl_Position = gm_Matrices[4] * vec4(in_Position.xy, 0.0, 1.0); }",
        "precision mediump float; varying vec4 colour; void main() { gl_FragColor = colour; }");
    const uint32_t quads = static_cast<uint32_t>(plants.size() / 4);
    const int texture = graphics.plain().texture;
    const auto picture = [&](auto&& draw) {
        graphics.clear(0xff000000);
        graphics.set_shader(shader);
        draw();
        graphics.set_shader(-1);
        std::vector<uint32_t> pixels(static_cast<size_t>(kSide * kSide));
        graphics.read(0, {0, 0, kSide, kSide}, reinterpret_cast<uint8_t*>(pixels.data()));
        return pixels;
    };
    std::vector<int> alone;
    for (uint32_t quad = 0; quad < quads; quad++) alone.push_back(graphics.add_mesh(&plants[4 * quad], 1));
    const int mesh = graphics.add_mesh(plants.data(), quads);
    const std::vector<uint32_t> expected = picture([&] { for (const int one : alone) graphics.draw_mesh(one, 0, 1, texture); });
    failures.check(std::count(expected.begin(), expected.end(), 0xff000000) < kSide * kSide / 4, "something is seen");
    failures.check(picture([&] { graphics.draw_mesh(mesh, 0, quads, texture); }) == expected, "all of them at once");
    failures.check(picture([&] {
        for (uint32_t from = 0; from < quads; from += 7) {
            graphics.draw_mesh(mesh, from, std::min(quads - from, 7u), texture);
            if (from % 5 == 0) graphics.draw_mesh(alone[0], 0, 0, texture);
        }
    }) == expected, "a few at a time");
    // What goes away takes nothing of another one along.
    const int other = graphics.add_mesh(floor.data(), floor.size() / 4);
    picture([&] { graphics.draw_mesh(other, 0, 100, texture); });
    graphics.remove_block(other);
    failures.check(picture([&] { graphics.draw_mesh(mesh, 0, quads, texture); }) == expected, "after another one is gone");
    graphics.remove_block(mesh);
    for (const int one : alone) graphics.remove_block(one);
    // What has one side is seen from there, both triangles of every quad, and from the other side nothing of it.
    std::vector<Corner> level, turned;
    for (int quad = 0; quad < kCells * kCells; quad++) {
        constexpr float kCell = static_cast<float>(kSide) / kCells;
        const float left = static_cast<float>(quad % kCells) * kCell, top = static_cast<float>(quad / kCells) * kCell;
        const Corner corners[] = {{left, top, 0, 0xffffffff, 0, 0}, {left + kCell, top, 0, 0xffffffff, 0, 0}, {left + kCell, top + kCell, 0, 0xffffffff, 0, 0}, {left, top + kCell, 0, 0xffffffff, 0, 0}};
        for (const size_t corner : {0, 1, 2, 3}) level.push_back(corners[corner]), turned.push_back(corners[3 - corner]);
    }
    const int surface = graphics.add_surface(kSide, kSide);
    const auto seen = [&](const std::vector<Corner>& corners, uint32_t depth) {
        const uint32_t count = static_cast<uint32_t>(corners.size() / 4);
        const int one = graphics.add_mesh(corners.data(), count, true);
        graphics.set_target(surface);
        graphics.set_depth(depth);
        picture([&] { graphics.draw_mesh(one, 0, count, texture); });
        std::vector<uint32_t> pixels(static_cast<size_t>(kSide * kSide));
        graphics.read(surface, {0, 0, kSide, kSide}, reinterpret_cast<uint8_t*>(pixels.data()));
        graphics.set_depth(0);
        graphics.reset_target();
        graphics.remove_block(one);
        return std::count(pixels.begin(), pixels.end(), 0xffffffff);
    };
    failures.check(!share_corners(level.data(), level.size() / 4, 16384, true).order.empty(), "a level net has its knots in common");
    const auto front = seen(level, Graphics::kOneSided), back = seen(turned, Graphics::kOneSided);
    failures.check(std::max(front, back) == kSide * kSide && std::min(front, back) == 0, "all of it from one side and nothing from the other: " + std::to_string(front) + ", " + std::to_string(back));
    failures.check(seen(level, 0) == kSide * kSide && seen(turned, 0) == kSide * kSide, "and from both where nobody asks for one");
    graphics.stop();
    test::close_context();
    printf("%s, %d wrong\n", failures.count ? "FAILED" : "good", failures.count);
    return failures.count ? 1 : 0;
}
