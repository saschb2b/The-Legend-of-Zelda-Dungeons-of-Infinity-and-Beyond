// Whether anything grows while the game goes on: the vertices that a picture sends, the textures, canvases and buffers that are there, and
// the memory that this program has asked for. And whether a picture ever has to wait until a shader is translated: they come between the
// pictures, for the title while its light waits in the dark (view/shader_set.h).
//
//   test_view_growth REFERENCE FOLDER [MINUTES]
//
// REFERENCE is the folder that docs/TESTS.md describes, the game's saves go to FOLDER. The game stays for so many minutes in each of the
// places below, first in the title: one if left out. The calls that draw are left out, so a minute of the game takes a few seconds.
#include <malloc.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <string_view>
#include <vector>

#include "draw_context.h"
#include "library_engine.h"
#include "script/native_code.h"
#include "system/real_files.h"
#include "view/read.h"

using namespace beyond;

namespace {

size_t held = 0;  // bytes

void* take(size_t size) {
    void* const memory = std::malloc(size > 0 ? size : 1);
    if (!memory) std::abort();
    held += malloc_usable_size(memory);
    return memory;
}

void give_back(void* memory) {
    if (memory) held -= malloc_usable_size(memory);
    std::free(memory);
}

}  // namespace

void* operator new(size_t size) { return take(size); }
void operator delete(void* memory) noexcept { give_back(memory); }
void operator delete(void* memory, size_t) noexcept { give_back(memory); }

namespace {

// --- What OpenGL gets ------------------------------------------------------------------------------------------------

double sent = 0;  // bytes of vertices
decltype(OpenGL::BufferSubData) send_part = nullptr;
decltype(OpenGL::BufferData) send_all = nullptr;

void* find(const char* name) {
    void* const found = test::find(name);
    if (std::strcmp(name, "glBufferSubData") == 0) {
        send_part = reinterpret_cast<decltype(send_part)>(found);
        const decltype(send_part) counted = [](uint32_t target, ptrdiff_t offset, ptrdiff_t size, const void* data) {
            sent += static_cast<double>(size);
            send_part(target, offset, size, data);
        };
        return reinterpret_cast<void*>(counted);
    }
    if (std::strcmp(name, "glBufferData") == 0) {
        send_all = reinterpret_cast<decltype(send_all)>(found);
        const decltype(send_all) counted = [](uint32_t target, ptrdiff_t size, const void* data, uint32_t usage) {
            if (data) sent += static_cast<double>(size);
            send_all(target, size, data, usage);
        };
        return reinterpret_cast<void*>(counted);
    }
    return found;
}

// How many textures, canvases and buffers there are. Shaders become more while the title is shown, and then never again.
int count_things() {
    const auto left = [](const char* made, const char* removed) { return test::calls[made] - test::calls[removed]; };
    return left("GenTextures", "DeleteTextures") + left("GenFramebuffers", "DeleteFramebuffers") + left("GenBuffers", "DeleteBuffers");
}

// --- Where the game stays --------------------------------------------------------------------------------------------

constexpr int64_t kMinute = 60 * 60;       // steps
constexpr int64_t kSettles = 15 * 60;      // after which everything is there that a place needs. The rooms beside it are built a little with each picture
constexpr int64_t kCompared = 5 * 60;      // so many pictures at the beginning and at the end
constexpr int64_t kEach = 5 * 60;          // in each room on the way through a floor
constexpr size_t kMemory = 8 << 20;        // for the rooms that nobody sees (view/workshop.h)

struct Stay {
    const char* name;
    const char* commands;                  // for the stage (tools/stage/Create_0.gml), each with the steps after the beginning
    int view;                              // 0 the flat one, otherwise the quality, -1: another one every second
    bool walks = false;                    // through a door from time to time
};
constexpr Stay kStays[] = {
    {"the title", "", 1},
    {"the first page of the menu", "1 menu", 3},
    {"the night in front of the castle", "1 play 0", 3},
    {"a room in the smallest quality", "1 floor 1;300 room 4;300 safe", 1},
    {"in the light one", "1 here", 2},
    {"in the full one", "1 here", 3},
    {"in the flat view", "1 here", 0},
    {"and in all of them in turns", "1 here", -1},
    {"on the way through a floor", "1 floor 9;300 room 1;300 safe", 1, true},
    {"and in one of its rooms", "1 here", 1},
    {"the village", "1 floor 6;300 room 0", 3},
    {"the arcade", "1 room 7", 3},
    {"a machine in it", "1 beside oArcade_Zerberk", 1},
};

// The least that some pictures needed: single ones make something new, and memory is only given back from time to time.
struct Load {
    double sent = 1e18, things = 1e18, memory = 1e18;
    void add(double picture) {
        sent = std::min(sent, picture);
        things = std::min(things, static_cast<double>(count_things()));
        memory = std::min(memory, static_cast<double>(held));
    }
};

struct Tour : TestEngine {
    bool start(const std::string& reference, const std::string& folder, int64_t steps);
    void measure(const Stay& stay, int64_t begin, int64_t steps);
    void set_view(int view);
    double title_time();
    size_t late = 0;     // so many shaders were late so far
    bool waits = true;   // the title for its place,
    double time = 0;     // and stands at this step until then
};

bool Tour::start(const std::string& reference, const std::string& folder, int64_t steps) {
#ifdef BEYOND_SCRIPTS
    if (!open(reference + "/game", folder, program_folder() + "stage/beyond.pack", game_scripts, reference + "/original/game.droid")) return false;
#else
    return printf("this program has no scripts\n"), false;
#endif
    std::string commands, error;
    int64_t begin = 0;
    for (const Stay& stay : kStays) {
        for (const char* rest = stay.commands; *rest;) {
            const char* const end = rest + std::strcspn(rest, ";");
            char* text = nullptr;  // after the number
            const long long after = std::strtoll(rest, &text, 10);
            commands += std::to_string(begin + after) + std::string(text, static_cast<size_t>(end - text)) + "\n";
            rest = *end ? end + 1 : end;
        }
        for (int64_t step = 2 * kEach; stay.walks && step + kEach < steps; step += kEach) {
            const std::string now = std::to_string(begin + step);
            commands += now + " clear\n" + now + " doors 0\n" + now + " leave 60\n";
        }
        begin += steps;
    }
    if (!files.write("nova-stage.txt", {reinterpret_cast<const uint8_t*>(commands.data()), commands.size()}, error) ||
        !drawing.start(engine->game, find, error, true)) return printf("%s\n", error.c_str()), false;
    input.start(false);
    engine->picture.start(320, 240);
    window.show_game_in({0, 0, 320, 240});
    // Every player has this, no other test: it makes the program wait for its shaders.
    engine->hd_view.choice.switch_on({});
    engine->hd_view.workshop().keep(kMemory);
    engine->world.start();
    while (engine->hd_view.shaders().work()) {}  // as App::prepare() does
    return true;
}

void Tour::set_view(int view) {
    engine->scripts.globals().set("NovaHDView", view > 0 ? 1 : 0);
    engine->scripts.globals().set("NovaHDQuality", std::max(view, 1));
}

// The step at which the title is, or -1.
double Tour::title_time() {
    const Reference* const object = engine->assets.find("oTitle");
    Instance* const title = object ? engine->world.first(object->number) : nullptr;
    return title ? read_number(title->find(engine->memory.names.number("Time")), -1) : -1;
}

void Tour::measure(const Stay& stay, int64_t begin, int64_t steps) {
    const int64_t settles = &stay == kStays ? 2 * kSettles : kSettles;  // the title also builds the first room of an adventure
    Load first, last;
    for (int64_t number = 0; number < steps; number++) {
        set_view(stay.view >= 0 ? stay.view : static_cast<int>(number / 60 % 5));
        input.begin_step(begin + number);
        clock.begin_step(0);
        const bool shown = engine->world.step();
        mixer.advance(1 / clock.speed());  // as the program does without a device, otherwise no sound ever ends
        if (!shown) continue;
        sent = 0;
        engine->picture.draw(clock.microseconds());
        // As if each of them took long, so that the title has to wait, and what it does not show comes later.
        constexpr int kSlowly = 12;
        if (number % kSlowly == 0) engine->hd_view.shaders().work();
        if (waits = waits && !engine->vista.is_open(); waits) time = std::max(time, title_time());
        if (!waits) {
            ShaderSet& shaders = engine->hd_view.shaders();
            do shaders.rest(ShaderTime::kHeldUp);  // however long they take here
            while (shaders.work());
        }
        if (number >= settles && number < settles + kCompared) first.add(sent);
        if (number >= steps - kCompared) last.add(sent);
    }
    constexpr double kKilo = 1024, kMega = 1024 * 1024;
    const std::string name = stay.name;
    check(last.sent < 1.5 * first.sent + 16 * kKilo, name + ": a picture sends more and more");
    std::string names;
    for (const std::vector<std::string_view>& all = drawing.graphics.late_shaders(); late < all.size(); late++) (names += " ") += all[late];
    check(names.empty(), name + ": pictures had to wait for these shaders:" + names);
    const Workshop& workshop = engine->hd_view.workshop();
    const bool plays = &stay > kStays + 1;  // the title and the menu are over
    const Workshop::Kept kept = workshop.kept();
    const bool fits = kept.bytes <= kMemory || kept.rooms <= Workshop::kAlways;
    if (plays && stay.view > 0) check(workshop.is_done() && fits, name + ": the rooms are ready, and those that nobody sees fit into their memory. " + workshop.report());
    if (stay.walks) return;  // the rooms that are kept need more and more until their memory is full
    check(last.things <= first.things, name + ": something is made again and again and never removed");
    check(last.memory < first.memory + (1 + 0.5 * static_cast<double>(steps) / kMinute) * kMega, name + ": it needs more and more memory");
    printf("%-34s %7.1f KB of vertices for a picture, then %7.1f; %4.0f things, then %4.0f; %6.2f MB, then %6.2f\n", stay.name, first.sent / kKilo, last.sent / kKilo,
           first.things, last.things, first.memory / kMega, last.memory / kMega);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("test_view_growth REFERENCE FOLDER [MINUTES]\n"), 0;
    const int64_t steps = std::max<int64_t>(count > 3 ? static_cast<int64_t>(std::atof(arguments[3]) * kMinute) : kMinute, 2 * kSettles + 2 * kCompared);
    if (!test::open_context(320, 240)) return 1;
    test::draw_nothing = true;
    Tour tour;
    if (!tour.start(arguments[1], arguments[2], steps)) return 1;
    int64_t begin = 0;
    for (const Stay& stay : kStays) {
        tour.measure(stay, begin, steps);
        begin += steps;
    }
    constexpr double kSpark = 45;  // with which the title begins to move (NovaTitle.gml)
    check(!tour.waits, "the place of the title is there");
    check(tour.time > 0 && tour.time < kSpark, "the light in the dark waits for it, at step " + std::to_string(tour.time));
    check(!tour.engine->world.ended(), "the game goes on");
    tour.engine->world.stop();
    tour.engine->picture.stop();
    tour.engine.reset();
    tour.drawing.stop();
    tour.input.stop();
    test::close_context();
    return result();
}
