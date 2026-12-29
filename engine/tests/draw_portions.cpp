// A picture can go to the graphics chip in portions, while others are drawn (Graphics::hold_back). It has to be the same to the last bit as one that goes at
// once, and so do the others.
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "painter.h"

using namespace beyond;
using namespace test;

namespace {

constexpr double kOneDrawing = 0;  // seconds. A portion is never less than that

// Some things that stay, as a view has them
struct Place {
    int kept[2] = {}, bright = 0, canvas = 0, fresh = 0;  // the last one is made for this picture only

    void make(Graphics& graphics) {
        for (int& surface : kept) surface = graphics.add_surface(kSide, kSide);
        bright = graphics.add_surface(kSide, kSide);
        canvas = graphics.add_surface(kSide, kSide);
    }
    std::vector<int> all() const { return {kept[0], kept[1], bright, canvas}; }
};

// A picture that chance puts together. It fills blocks anew, makes textures and surfaces and removes them again, keeps drawings for later, and sends what it has now and then.
void draw_picture(Painter& painter, const Place& place, Chance& chance, int& recordings) {
    Graphics& graphics = painter.graphics;
    graphics.set_view(0, 0, kSide, kSide, {0, 0, kSide, kSide});
    std::vector<int> sources = {painter.texture, place.kept[0], place.kept[1], place.bright};
    const auto draw = [&] {
        const float left = static_cast<float>(chance.below(20)), top = static_cast<float>(chance.below(20));
        const float right = left + static_cast<float>(4 + chance.below(20)), bottom = top + static_cast<float>(4 + chance.below(20));
        const int from = sources[static_cast<size_t>(chance.below(static_cast<int>(sources.size())))];
        const uint32_t colour = chance.colour();
        if (chance.below(4) == 0) graphics.draw_block(painter.block, painter.texture);
        else if (from != graphics.target()) painter.put(from, left, top, right, bottom, colour);
    };
    const auto draw_on = [&](int surface) {
        graphics.set_target(surface);
        for (int i = chance.below(4); i >= 0; i--) draw();
        graphics.reset_target();
    };
    graphics.begin_recording();
    draw();
    const Graphics::Recording recording = graphics.end_recording();
    bool has_recording = true;
    for (int i = 0; i < 12; i++) {
        const int is_bright = chance.below(3) == 0, passing = graphics.add_surface(kSide + is_bright, kSide);  // No other is as wide, so it is a new one
        if (is_bright) graphics.set_bright(passing, true);
        draw_on(passing);
        sources.push_back(passing);
        draw_on(place.all()[static_cast<size_t>(chance.below(3))]);
        if (chance.below(3) == 0) painter.fill(chance.colour());
        if (chance.below(5) == 0) graphics.remove_block(painter.block), painter.block = graphics.add_block(), painter.fill(chance.colour());
        if (chance.below(4) == 0) graphics.submit();
        if (chance.below(i <= 2 ? 8 : 4) == 0) graphics.release_recordings(), has_recording = false;
        else if (i == 2 && has_recording) graphics.set_target(place.canvas), graphics.draw_recording(recording, {}), graphics.reset_target(), recordings++;
        draw_on(place.canvas);
        sources.pop_back();
        graphics.remove_texture(passing);
        const int texture = graphics.add_texture({1, 1, {static_cast<uint8_t>(chance.below(256)), 200, 30, 255}});
        graphics.set_target(place.canvas);
        painter.put(texture, static_cast<float>(i), 0, static_cast<float>(i + 3), 9);
        graphics.reset_target();
        graphics.remove_texture(texture);
    }
}

// What somebody else draws in the meantime, with things of the same size
Picture draw_other(Painter& painter, Chance& chance) {
    Graphics& graphics = painter.graphics;
    graphics.set_view(0, 0, kSide, kSide, {0, 0, kSide, kSide});
    graphics.clear(chance.colour());
    const int passing = graphics.add_surface(kSide, kSide), texture = graphics.add_texture({1, 1, {static_cast<uint8_t>(chance.below(256)), 2, 3, 255}});
    graphics.set_target(passing);
    for (int i = 0; i < 3; i++) painter.put(i == 1 ? texture : painter.texture, static_cast<float>(chance.below(9)), 0, 20, static_cast<float>(9 + chance.below(9)), chance.colour());
    graphics.reset_target();
    painter.put(passing, 0, 0, kSide, kSide);
    graphics.remove_texture(passing);
    graphics.remove_texture(texture);
    graphics.end_picture();
    return painter.look();
}

struct Result {
    std::vector<Picture> pictures, others;
    int portions = 0, recordings = 0;
    size_t memory = 0, blocks = 0;
};

Result play(uint32_t seed, bool in_portions, Failures& failures) {
    Result result;
    Painter painter;
    std::string error;
    if (!failures.check(painter.start(error), error)) return result;
    Graphics& graphics = painter.graphics;
    Place place;
    place.make(graphics);
    Chance chance{seed}, other{seed + 1000};
    for (int number = 0; number < 3; number++) {
        int older = 0;
        draw_picture(painter, place, chance, older);  // an older one, which has gone long ago
        graphics.end_picture();
        if (in_portions) graphics.hold_back();
        draw_picture(painter, place, chance, result.recordings);
        if (in_portions) graphics.end_holding();
        graphics.end_picture();
        for (int i = 0; i < 20; i++) {
            if (graphics.send_portion(kOneDrawing)) result.portions++;
            result.others.push_back(draw_other(painter, other));
        }
        while (graphics.send_portion(kOneDrawing)) result.portions++;
        for (const int surface : place.all()) result.pictures.push_back(painter.look(surface));
    }
    result.blocks = graphics.count_blocks();
    result.memory = graphics.count_surfaces();
    graphics.stop();
    return result;
}

void test_by_chance(Failures& failures) {
    constexpr int kSeeds = 60, kRounds = kSeeds * 3;
    int portions = 0, recordings = 0;
    for (uint32_t seed = 1; seed <= kSeeds; seed++) {
        const Result whole = play(seed, false, failures), parts = play(seed, true, failures);
        const std::string name = "seed " + std::to_string(seed);
        failures.check(whole.pictures == parts.pictures, name + ": the picture is another one in portions");
        failures.check(whole.others == parts.others, name + ": what was drawn in the meantime is another one");
        failures.check(whole.blocks == parts.blocks && whole.memory == parts.memory, name + ": nothing is left of it");
        failures.check(whole.portions == 0 && parts.portions > 60, name + ": it goes in " + std::to_string(parts.portions) + " portions");
        failures.check(whole.recordings == parts.recordings, name + ": the same rounds drew a recording");
        portions += parts.portions;
        recordings += parts.recordings;
    }
    failures.check(recordings > kRounds / 2, "a recording was drawn in " + std::to_string(recordings) + " of " + std::to_string(kRounds) + " rounds");
    printf("%d pictures in %d portions, %d of %d rounds with a recording\n", kSeeds, portions, recordings, kRounds);
}

// Whoever needs it earlier gets it, and nobody has to say that it was held back.
void test_hurry(Failures& failures) {
    struct Case {
        const char* name;
        std::function<void(Painter&, const Place&)> hurry;
        bool is_in_time;  // Nothing has to wait for it.
    };
    const uint8_t grey[4] = {128, 128, 128, 255};
    const Case cases[] = {
        {"somebody reads it", [](Painter& painter, const Place& place) { painter.look(place.canvas); }, false},
        {"a texture gets other pixels", [&](Painter& painter, const Place&) { painter.graphics.fill_texture(painter.texture, {0, 0, 1, 1}, grey); }, false},
        {"a surface gets another size", [](Painter& painter, const Place& place) { painter.graphics.resize_surface(place.bright, 5, 5); }, false},
        {"a surface gets finer pixels", [](Painter& painter, const Place& place) { painter.graphics.set_detail(place.bright, {2, 2}); }, false},
        {"a new surface gets brighter colours", [](Painter& painter, const Place& place) { painter.graphics.set_bright(place.fresh, true); }, true},
        {"a new surface gets another size", [](Painter& painter, const Place& place) { painter.graphics.resize_surface(place.fresh, 5, 5); }, true},
        {"a surface gets smaller copies", [](Painter& painter, const Place& place) { painter.graphics.add_smaller(place.kept[0]); }, false},
        {"a block gets other corners", [](Painter& painter, const Place&) { painter.fill(kRed); }, true},
        {"a block goes", [](Painter& painter, const Place&) { painter.graphics.remove_block(painter.block); }, true},
        {"a surface goes", [](Painter& painter, const Place& place) { painter.graphics.remove_texture(place.bright); }, true},
        {"the window is looked at", [](Painter& painter, const Place&) { painter.look(); }, true},
    };
    for (const Case& one : cases) {
        Picture found[2];
        for (const bool in_portions : {false, true}) {
            Painter painter;
            std::string error;
            if (!failures.check(painter.start(error), error)) return;
            Graphics& graphics = painter.graphics;
            Place place;
            place.make(graphics);
            if (in_portions) graphics.hold_back();
            for (const int surface : {place.kept[0], place.bright}) painter.cover(surface, kGreen);
            place.fresh = graphics.add_surface(kSide, kSide);
            graphics.set_target(place.canvas);
            painter.put(place.bright, 3, 3, 20, 20);
            painter.put(place.kept[0], 9, 2, 30, 12, kBlue);
            graphics.draw_block(painter.block, painter.texture);
            graphics.reset_target();
            if (in_portions) graphics.end_holding();
            graphics.end_picture();
            const bool waited = graphics.has_held();
            if (in_portions) failures.check(waited && graphics.send_portion(kOneDrawing), std::string(one.name) + ": something waits");
            one.hurry(painter, place);
            if (in_portions) failures.check(graphics.has_held() == one.is_in_time, std::string(one.name) + (one.is_in_time ? ": it has time" : ": all of it has gone"));
            while (graphics.send_portion(kOneDrawing)) {}
            found[in_portions] = painter.look(place.canvas);
            graphics.stop();
        }
        failures.check(found[0] == found[1], std::string(one.name) + ": it is the same as at once");
    }
}

}  // namespace

int main() {
    Failures failures;
    if (!test::open_context(kSide, kSide)) return 1;
    test_hurry(failures);
    test_by_chance(failures);
    test::close_context();
    printf("%s, %d wrong\n", failures.count ? "FAILED" : "good", failures.count);
    return failures.count ? 1 : 0;
}
