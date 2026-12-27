// Pictures that nobody sees are not drawn (Graphics::begin_picture). Whatever is looked at afterwards has to be the same to the last bit as if they were.
//
// First the cases one by one, then 1600 pictures that chance puts together, drawn twice: once all of them, and once only what somebody needs.
#include <cstdio>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

using Seen = Graphics::Seen;
using Picture = std::vector<uint32_t>;

constexpr uint32_t kRed = 0xff0000ff, kGreen = 0xff00ff00, kBlue = 0xffff0000, kWhite = 0xffffffff;
constexpr int kSide = 32;

struct Painter {
    Graphics graphics;
    int texture = 0, block = 0;

    bool start(std::string& error) {
        if (!graphics.start(test::find, error)) return false;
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

// --- One by one ------------------------------------------------------------------------------------------------------

// A picture as the game has it: a scene of its own, a frame around that, and the window.
void draw_picture(Painter& painter, int scene, int frame, uint32_t colour) {
    Graphics& graphics = painter.graphics;
    graphics.set_view(0, 0, kSide, kSide, {0, 0, kSide, kSide});
    graphics.clear(0xff000000);
    painter.cover(scene, colour);
    graphics.set_target(frame);
    graphics.clear(kBlue);
    painter.put(scene, 3, 3, 29, 29);
    graphics.reset_target();
    painter.put(frame, 0, 0, kSide, kSide);
    graphics.end_picture();
}

void test_cases(Failures& failures) {
    Painter painter;
    std::string error;
    if (!failures.check(painter.start(error), error)) return;
    Graphics& graphics = painter.graphics;
    const int scene = painter.fleeting(true), frame = painter.fleeting(), kept = graphics.add_surface(kSide, kSide);
    draw_picture(painter, scene, frame, kGreen);
    const Picture green = painter.look(), green_frame = painter.look(frame);
    draw_picture(painter, scene, frame, kRed);
    const Picture red = painter.look();
    failures.check(green != red && graphics.count_left_out() == 0, "all of them are drawn until somebody says that nobody looks");

    graphics.begin_picture(Seen::kNobody);
    draw_picture(painter, scene, frame, kGreen);
    failures.check(graphics.count_left_out() == 1, "nothing of this one is drawn");
    graphics.draw_last();
    failures.check(painter.look() == green, "but it is there for whoever looks at the window later");

    graphics.begin_picture(Seen::kNobody);
    draw_picture(painter, scene, frame, kRed);
    graphics.begin_picture(Seen::kNobody);
    draw_picture(painter, scene, frame, kGreen);
    graphics.copy(kept, 0, 0, frame, {0, 0, kSide, kSide});  // a script keeps the last picture in a step
    graphics.begin_picture(Seen::kNobody);
    draw_picture(painter, scene, frame, kRed);
    for (int i = 0; i < 3; i++) {
        graphics.begin_picture(Seen::kNobody);
        draw_picture(painter, scene, frame, kRed);
    }
    failures.check(painter.look(kept) == green_frame, "what a script has kept of a picture that nobody saw is right");
    failures.check(graphics.count_left_out() == 2, "no more than the last two are kept");

    graphics.begin_picture(Seen::kWhole);
    draw_picture(painter, scene, frame, kGreen);
    failures.check(painter.look() == green && graphics.count_left_out() == 1, "somebody sees this one");
    failures.check(!graphics.has_missed(), "nothing was missing so far");

    // The one before it cannot be drawn any more, because its scene has something else now.
    graphics.begin_picture(Seen::kNobody);
    draw_picture(painter, scene, frame, kRed);
    painter.look(scene);
    painter.cover(scene, kGreen);
    painter.look(scene);
    graphics.begin_picture(Seen::kWhole);
    painter.cover(0, kWhite);
    graphics.end_picture();
    failures.check(!graphics.has_missed(), "every picture covers the window, so nobody needs what was there before");

    // One that is read although nobody has drawn on it for two pictures
    graphics.begin_picture(Seen::kNobody);
    draw_picture(painter, scene, frame, kGreen);
    graphics.begin_picture(Seen::kNobody);
    graphics.end_picture();
    graphics.begin_picture(Seen::kNobody);
    graphics.end_picture();
    graphics.let_go(scene);
    painter.look(scene);
    failures.check(!graphics.has_missed(), "nobody needs what was let go");
    painter.look(frame);
    failures.check(graphics.has_missed(), "that is too long ago, and it says so");
    graphics.stop();
}

// What the last picture was drawn with is another thing in the next one.
void test_changes(Failures& failures) {
    for (int what = 0; what < 5; what++) {
        Painter painter;
        std::string error;
        if (!failures.check(painter.start(error), error)) return;
        Graphics& graphics = painter.graphics;
        const int frame = painter.fleeting(), other = graphics.add_texture({1, 1, {90, 200, 30, 255}});
        int canvas = graphics.add_surface(kSide, kSide);
        painter.cover(canvas, kRed);
        const auto draw = [&] {
            graphics.set_target(frame);
            graphics.clear(kGreen);
            painter.put(canvas, 8, 8, 30, 30);
            painter.put(other, 1, 1, 9, 9);
            graphics.draw_block(painter.block, painter.texture);
            graphics.reset_target();
            graphics.end_picture();
        };
        graphics.begin_picture(Seen::kNobody);
        draw();
        const Picture right = painter.look(frame);
        graphics.begin_picture(Seen::kNobody);
        draw();
        graphics.begin_picture(Seen::kNobody);
        const std::string name = std::to_string(what);
        const uint8_t grey[4] = {128, 128, 128, 255};
        if (what == 0) painter.fill(kBlue);
        if (what == 1) graphics.remove_block(painter.block), painter.block = graphics.add_block(), painter.fill(kBlue);
        if (what == 2) graphics.remove_texture(other), graphics.add_texture({1, 1, {1, 2, 3, 255}});
        if (what == 3) graphics.remove_texture(canvas), canvas = graphics.add_surface(kSide, kSide);
        if (what == 4) graphics.fill_texture(other, {0, 0, 1, 1}, grey);
        const Picture found = painter.look(frame);
        if (what < 4) failures.check(found == right && !graphics.has_missed(), "drawn later with what it had then: " + name);
        else failures.check(graphics.has_missed(), "a texture has other pixels, so nobody can draw it any more");
        graphics.stop();
    }
}

struct Chance {
    uint32_t state;
    int below(int end) {
        state = state * 1664525u + 1013904223u;
        return static_cast<int>((state >> 8) % static_cast<uint32_t>(end));
    }
    uint32_t colour() { return static_cast<uint32_t>(below(1 << 24)) | static_cast<uint32_t>(100 + below(156)) << 24; }
};

// A tenth of every picture is the one before it. Walls that stand in water have less. Somebody sees only the last one, and so many before it are drawn for
// that. Gives whether something was missing.
bool play_echoes(int soon, bool leaves_out, Picture& last, Failures& failures) {
    Painter painter;
    std::string error;
    if (!failures.check(painter.start(error), error)) return true;
    Graphics& graphics = painter.graphics;
    const int scene = painter.fleeting(true), soft = painter.fleeting(true);
    Chance chance{7};
    for (int left = 30; left >= 0; left--) {
        if (leaves_out) graphics.begin_picture(left == 0 ? Seen::kWhole : left <= soon ? Seen::kSoon : Seen::kNobody);
        graphics.set_view(0, 0, kSide, kSide, {0, 0, kSide, kSide});
        graphics.clear(0xff000000);
        painter.cover(scene, chance.colour());
        graphics.set_target(scene);
        painter.put(soft, 0, 0, kSide, kSide, 0x1affffff);
        graphics.reset_target();
        painter.cover(soft, kWhite, scene);
        painter.cover(0, kWhite, soft);
        graphics.end_picture();
    }
    last = painter.look();
    const bool has_missed = graphics.has_missed();
    graphics.stop();
    return has_missed;
}

void test_echoes(Failures& failures) {
    Picture right, found;
    play_echoes(0, false, right, failures);
    const int enough = static_cast<int>(Graphics::kEchoes) - 2;
    failures.check(!play_echoes(enough, true, found, failures) && found == right, "of what is so long ago nothing can be seen");
    failures.check(play_echoes(enough - 1, true, found, failures), "that is not long enough, and it says so");
}

// --- By chance -------------------------------------------------------------------------------------------------------

struct Result {
    std::vector<Picture> pictures;  // of those that somebody sees, and what stays at the end
    bool has_missed = false;
    int left_out = 0;
};

// The same pictures each time. With `leaves_out` some of them are for nobody.
Result play(uint32_t seed, bool leaves_out, Failures& failures) {
    Result result;
    Painter painter;
    std::string error;
    if (!failures.check(painter.start(error), error)) return result;
    Graphics& graphics = painter.graphics;
    Chance chance{seed};
    // Only the first one is looked at in the next picture, and it is drawn from nothing but textures.
    const int fleeting[3] = {painter.fleeting(), painter.fleeting(true), painter.fleeting()};
    const int kept[2] = {graphics.add_surface(kSide, kSide), graphics.add_surface(kSide, kSide)};
    for (int number = 0; number < 40; number++) {
        const int who = chance.below(6);
        const Seen seen = who == 0 ? Seen::kWhole : who == 1 ? Seen::kSoon : Seen::kNobody;
        if (leaves_out) graphics.begin_picture(seen);
        graphics.set_view(0, 0, kSide, kSide, {0, 0, kSide, kSide});
        graphics.clear(chance.colour());
        const int passing = graphics.add_surface(kSide, kSide);
        std::vector<int> sources = {painter.texture, fleeting[0], kept[0], kept[1]};  // those of the last picture are still there
        const auto draw = [&](bool alone) {
            const float left = static_cast<float>(chance.below(20)), top = static_cast<float>(chance.below(20));
            const int from = alone ? painter.texture : sources[static_cast<size_t>(chance.below(static_cast<int>(sources.size())))];
            if (chance.below(5) == 0) graphics.draw_block(painter.block, painter.texture);
            else if (from != graphics.target()) painter.put(from, left, top, left + static_cast<float>(4 + chance.below(20)), top + static_cast<float>(4 + chance.below(20)), chance.colour());
        };
        const auto draw_on = [&](int surface, bool alone) {
            graphics.set_target(surface);
            for (int i = chance.below(4); i >= 0; i--) draw(alone);
            graphics.reset_target();
        };
        for (int i = chance.below(3); i > 0; i--) draw_on(kept[chance.below(2)], false);
        for (int i = 0; i < 3; i++) {
            if (i == 1) {
                painter.cover(fleeting[i], chance.colour());
            } else {
                graphics.set_target(fleeting[i]);
                graphics.clear(chance.colour());
                graphics.reset_target();
            }
            draw_on(fleeting[i], i == 0);
            if (i > 0) sources.push_back(fleeting[i]);
            if (chance.below(3) == 0) draw_on(passing, false), sources.push_back(passing);
            if (chance.below(8) == 0) graphics.submit();
            if (chance.below(8) == 0) painter.fill(chance.colour());
        }
        for (int i = chance.below(8); i > 0; i--) {
            const int on = chance.below(5);
            if (on == 0) draw_on(kept[chance.below(2)], false);
            else if (on < 3) draw_on(fleeting[on], false);
            else draw(false);
            if (chance.below(20) == 0) graphics.submit();
        }
        graphics.remove_texture(passing);
        graphics.end_picture();
        result.left_out += static_cast<int>(graphics.count_left_out());
        if (seen == Seen::kWhole) result.pictures.push_back(painter.look());
    }
    for (const int surface : kept) result.pictures.push_back(painter.look(surface));
    result.has_missed = graphics.has_missed();
    graphics.stop();
    return result;
}

// Here something is drawn on the surfaces that stay at any time, so now and then nobody can draw a picture any more that was left out. Then it has to say so.
void test_by_chance(Failures& failures) {
    constexpr int kSeeds = 40;
    int left_out = 0, right = 0;
    for (uint32_t seed = 1; seed <= kSeeds; seed++) {
        const Result all = play(seed, false, failures), some = play(seed, true, failures);
        if (some.has_missed) continue;
        left_out += some.left_out;
        size_t first = 0;
        while (first < all.pictures.size() && first < some.pictures.size() && all.pictures[first] == some.pictures[first]) first++;
        const bool same = first == all.pictures.size() && first == some.pictures.size();
        right += same;
        failures.check(same, "seed " + std::to_string(seed) + ": picture " + std::to_string(first) + " of " + std::to_string(all.pictures.size()) + " is another one");
    }
    failures.check(right > kSeeds / 2 && left_out > 20 * right, "in " + std::to_string(right) + " nothing was missing, and " + std::to_string(left_out) + " parts were left out");
}

// Some canvases are as large as the window of a phone, and are needed once.
void test_spares(Failures& failures) {
    Painter painter;
    std::string error;
    if (!failures.check(painter.start(error), error)) return;
    Graphics& graphics = painter.graphics;
    const auto pass = [&](int pictures) {
        for (int i = 0; i < pictures; i++) {
            graphics.begin_picture(Seen::kWhole);
            painter.cover(0, kWhite);
            graphics.end_picture();
        }
    };
    pass(3);
    const size_t before = graphics.memory();
    graphics.remove_texture(graphics.add_surface(2 * kSide, kSide));
    pass(60);
    failures.check(graphics.memory() == before + 2 * kSide * kSide * 4, "a removed canvas waits for the next one of its size");
    pass(700);
    failures.check(graphics.memory() == before, "but not for longer than ten seconds");
    graphics.stop();
}

}  // namespace

int main() {
    Failures failures;
    if (!test::open_context(kSide, kSide)) return 1;
    test_cases(failures);
    test_spares(failures);
    test_changes(failures);
    test_echoes(failures);
    test_by_chance(failures);
    test::close_context();
    printf("%s, %d wrong\n", failures.count ? "FAILED" : "good", failures.count);
    return failures.count ? 1 : 0;
}
