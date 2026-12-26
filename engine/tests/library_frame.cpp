// Whole pictures of dungeon rooms with everything in them: how many calls of OpenGL they take, how long everything but the drawing
// itself takes, and whether another part of the program can take over what lies on the layers.
//
//   test_library_frame REFERENCE FOLDER [FLOOR]
//
// REFERENCE is the folder that docs/TESTS.md describes, the game's saves go to FOLDER. The game goes through the rooms of a floor
// by itself, the same way as in screens/floor-1. The test fails if a picture takes more calls than it should.
#include <algorithm>
#include <ctime>

#include <cstdio>
#include <string>
#include <vector>

#include "archives.h"
#include "core/png.h"
#include "draw_context.h"
#include "library_engine.h"

using namespace beyond;

namespace {

constexpr int kWidth = 1280, kHeight = 960;
constexpr int64_t kFirst = 500, kLast = 800;  // steps in which the game goes from room to room
constexpr int kMostCalls = 350;

// The time that this thread really worked, whatever else the computer does.
double milliseconds() {
    timespec now;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now);
    return static_cast<double>(now.tv_sec) * 1e3 + static_cast<double>(now.tv_nsec) / 1e6;
}

double middle(std::vector<double> numbers) {
    std::sort(numbers.begin(), numbers.end());
    return numbers.empty() ? 0 : numbers[numbers.size() / 2];
}

struct Tour : TestEngine {
    bool start(const std::string& reference, const std::string& folder, const std::string& floor);
    bool step(int64_t number);  // false if no picture may be drawn after it
    void draw() { engine->picture.draw(clock.microseconds()); }
    void measure();
    void take_over();
    void add_sprite();
};

bool Tour::start(const std::string& reference, const std::string& folder, const std::string& floor) {
    if (!open(reference, folder, "pictures.droid")) return false;
    const std::string commands = "200 tour " + floor + "\n318 seed 7\n319 enter\n";
    std::string error;
    if (!files.write("nova-stage.txt", {reinterpret_cast<const uint8_t*>(commands.data()), commands.size()}, error) ||
        !drawing.start(engine->game, test::find, error, true)) {
        return printf("%s\n", error.c_str()), false;
    }
    input.controllers.add_script({{5, 12, 11}, {40, 1, 44}, {100, 1, 104}, {165, 1, 169}});
    input.start(false);
    engine->picture.start(kWidth, kHeight);
    engine->world.start();
    return true;
}

bool Tour::step(int64_t number) {
    input.begin_step(number);
    clock.begin_step(0);
    return engine->world.step();
}

void Tour::measure() {
    std::vector<double> times, step_times;
    int64_t most_calls = 0, most_step = 0, most_instances = 0;
    double calls = 0;
    std::map<std::string, int> all;
    for (int64_t number = kFirst; number < kLast; number++) {
        const double begin = milliseconds();
        const bool can_draw = step(number);
        const double between = milliseconds();
        if (!can_draw) continue;
        test::forget_calls();
        test::draw_nothing = true;
        draw();
        test::draw_nothing = false;
        step_times.push_back(between - begin);
        times.push_back(milliseconds() - between);
        const int64_t count = test::total_calls();
        calls += static_cast<double>(count);
        for (const auto& [name, times_called] : test::calls) all[name] += times_called;
        if (count > most_calls) most_calls = count, most_step = number;
        most_instances = std::max<int64_t>(most_instances, engine->world.lists.count(kAll));
    }
    const int pictures = static_cast<int>(times.size());
    printf("%d pictures, up to %lld instances awake\n", pictures, static_cast<long long>(most_instances));
    printf("calls of OpenGL: %.1f, at most %lld in step %lld\n", calls / pictures, static_cast<long long>(most_calls),
           static_cast<long long>(most_step));
    for (const auto& [name, count] : all) {
        if (count > pictures / 10) printf("    %-28s %6.1f\n", name.c_str(), static_cast<double>(count) / pictures);
    }
    printf("milliseconds without the graphics processor: %.3f, at most %.3f. The step before it: %.3f, at most %.3f\n", middle(times),
           *std::max_element(times.begin(), times.end()), middle(step_times), *std::max_element(step_times.begin(), step_times.end()));
    check(most_calls <= kMostCalls, "a picture takes " + std::to_string(most_calls) + " calls of OpenGL");
}

// What the HD-2D view does: it has a part in some views, and there it takes some of what lies on the layers, or everything.
void Tour::take_over() {
    struct Taker {
        bool takes_part = true, take_tiles = false, take_all = false;
        int begun = 0, ended = 0, before = 0, after = 0, tiles = 0, instances = 0, others = 0;
    } taker;
    engine->picture.other.self = &taker;
    engine->picture.other.begin = [](void* self) {
        static_cast<Taker*>(self)->begun++;
        return static_cast<Taker*>(self)->takes_part;
    };
    engine->picture.other.before = [](void* self, Layer&) { static_cast<Taker*>(self)->before++; };
    engine->picture.other.after = [](void* self, Layer&) { static_cast<Taker*>(self)->after++; };
    engine->picture.other.end = [](void* self) { static_cast<Taker*>(self)->ended++; };
    engine->picture.other.element = [](void* self, Layer&, const Element& element) {
        Taker& me = *static_cast<Taker*>(self);
        (element.kind == Element::kInstance ? me.instances : element.kind == Element::kTileMap ? me.tiles : me.others)++;
        return me.take_all || (me.take_tiles && element.kind == Element::kTileMap);
    };
    const auto draws = [&](bool takes_part, bool take_tiles, bool take_all) {
        taker = {};
        taker.takes_part = takes_part;
        taker.take_tiles = take_tiles;
        taker.take_all = take_all;
        test::forget_calls();
        draw();
        return test::calls["DrawArrays"] + test::calls["DrawElements"];
    };
    int views = 0, layers = 0, tiles = 0;
    for (const View& view : engine->world.room.views) views += view.visible && engine->world.cameras.find(view.camera);
    for (const Layer* layer : engine->world.layers.all()) {
        layers += layer->visible;
        tiles += layer->visible && engine->world.layers.tile_map_of(*layer);
    }
    const int before = draws(false, false, false);
    check(views > 0 && taker.begun == views, "it is asked at the beginning of each view");
    check(taker.ended + taker.before + taker.after + taker.tiles + taker.instances + taker.others == 0, "and not again if it has no part in it");
    check(draws(true, false, false) == before, "watching changes nothing");
    check(taker.begun == views && taker.ended == views, "every view begins and ends");
    check(taker.before == views * layers && taker.after == views * layers, "every visible layer is told once in each view");
    check(taker.tiles >= views * tiles && taker.instances > 0, "every thing is asked for");
    const int instances = taker.instances;
    const int without_tiles = draws(true, true, false);
    check(without_tiles < before, "taken tile maps are not drawn");
    const int without_all = draws(true, false, true);
    check(without_all < without_tiles && taker.instances >= instances / 2, "taken things are not drawn");
    printf("calls that draw: %d, without tile maps %d, without anything on the layers %d\n", before, without_tiles, without_all);
    engine->picture.other = {};
}

// A picture that our additions bring for sprite_add: two of 3 x 2 pixels side by side.
void Tour::add_sprite() {
    const std::vector<uint8_t> pack = make_archive({{"buttons/two.png", write_png({6, 2, std::vector<uint8_t>(48, 200)})}});
    std::string error;
    check(call("sprite_add", {"buttons/two.png", 2, 0, 0, 0, 0}).real() == -1, "sprite_add without the pack");
    check(files.set_added(view(pack), {"buttons/two.png"}, error), "set_added: " + error);
    const Value sprite = call("sprite_add", {"buttons/two.png", 2, 0, 0, 1, 2});
    check(sprite.is_reference() && call("sprite_get_number", {sprite}).real() == 2 && call("sprite_get_width", {sprite}).real() == 3, "sprite_add from the pack");
    for (const auto& [width, height] : {std::pair(4096, 1), std::pair(1, 4096), std::pair(4097, 1), std::pair(1, 4097)}) {
        const std::vector<uint8_t> large = make_archive({{"large.png", write_png({width, height, std::vector<uint8_t>(static_cast<size_t>(4 * width * height), 200)})}});
        check(files.set_added(view(large), {"large.png"}, error), "set_added: " + error);
        const bool is_there = call("sprite_add", {"large.png", 1, 0, 0, 0, 0}).is_reference();
        check(is_there == (width + height == 4097), "sprite_add with " + std::to_string(width) + " x " + std::to_string(height) + " pixels");
    }
    files.set_added({}, {}, error);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("test_library_frame REFERENCE FOLDER [FLOOR]\n"), 0;
    if (!test::open_context(kWidth, kHeight)) return 1;
    Tour tour;
    if (!tour.start(arguments[1], arguments[2], count > 3 ? arguments[3] : "1")) return 1;
    for (int64_t number = 0; number < kFirst; number++) {
        test::draw_nothing = number < kFirst - 5;
        if (tour.step(number)) tour.draw();
    }
    tour.measure();
    tour.take_over();
    tour.add_sprite();
    check(!tour.engine->world.ended() && tour.drawing.graphics.target_count() == 0, "the game goes on");
    tour.engine->world.stop();
    tour.engine->picture.stop();
    tour.engine.reset();
    tour.drawing.stop();
    tour.input.stop();
    test::close_context();
    return result();
}
