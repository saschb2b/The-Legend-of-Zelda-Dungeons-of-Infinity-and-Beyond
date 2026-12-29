// What the HD-2D view asks of the graphics processor in a dungeon, in all qualities and beside the flat view: calls of OpenGL,
// changes of the target, pixels and reads of textures. And whether a picture leaves something behind when the view is switched off.
//
//   test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [shaders] [software] [coarse] [snow] [hour=HOUR] [shower=HOUR] [hdr]
//   test_view_frame ORIGINAL FOLDER FLOOR WIDTH HEIGHT PACK [shaders] [software] [coarse] [snow] [hour=HOUR] [shower=HOUR] [hdr] [behind] [edges | sight] [walk] [only=QUALITY]
//   … [NovaSpring | NovaSummer | NovaAutumn | NovaPumpkins]: the middle of that season (NovaSeasons.gml)
//   … [settled] [quality=1 to 4]: the picture after a second in each room, and not right after the first ones there. Only one of the qualities
//
// REFERENCE is the folder that docs/TESTS.md describes, the game's saves go to FOLDER. The game goes through ten rooms of a floor by
// itself, once for the time and once with shaders that count what they read. This needs a normal OpenGL and not one for handhelds.
// With PACK it is the game that players have: ORIGINAL is the folder with the original, PACK has the additions of a staged copy of game/
// (tools/stage.py), and the program is built with its scripts. Then it goes through every room of the floor, and with FLOOR:ROOM to nine places
// of that room.
// With `shaders` every target and every shader has a line of its own, first of the picture that reads most and then of the mean one, and one
// says how often each function of OpenGL is called. The times are those of this computer's graphics processor, and with `software` those of
// Mesa's own renderer. `coarse` looks only at the smallest quality, with a single pixel for one of the game. With `snow` it is winter in the village.
// `hour=18.5` is the time there, which is noon without it, and `shower=14` a shower that begins at that whole hour (both need PACK).
// With `walk` he goes about in each room, or in the given one, and then through one of its doors, and every single picture is counted: no picture of the
// way may read more than the mean of the others may. A line for each room says which one read most. `only=1` looks at one quality, from 1 to 4.
// `hdr` draws as for a display with HDR, without the way to it (hdr_picture.h), and says how long the same pictures take without that. The limits are
// for devices without such a display.
// `behind` looks from behind the player, in each room and place to another side. That needs PACK, and has no limits here (docs/VIEW.md, "The eye behind him").
// `edges` visits the whole floor and lists gaps at the exposed sides of solid boxes (tests/empty_edges.h). Needs PACK.
// `sight` also looks at the pixels of longer gaps from both cameras (tests/edge_sight.h).
// If FLOOR is `title` it is our own title, without PACK from the original game in REFERENCE/original with the additions beside this program:
// its whole course until the camera has rested for a while. `flight` is the way from there through the menu into a new adventure.
//
// It fails if a view asks for more than docs/VIEW.md allows, enters a target twice in a picture or leaves something behind.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "carved.h"
#include "data/additions.h"
#include "draw_context.h"
#include "library_engine.h"
#include "script/native_code.h"
#include "system/real_files.h"
#include "view/quality.h"

#include "tests/edge_sight.h"
#include "tests/model_pack.h"

using namespace beyond;

namespace {

constexpr int64_t kFirst = 400;                // the step in which the game begins to go from room to room
constexpr int64_t kEach = 20;                  // steps of a room. The tour of the reference takes 40,
constexpr int64_t kSettled = 60;               // and one that waits until everything there has settled so many
constexpr int kPlaces = 9;                     // of a single room, in three rows
constexpr int64_t kWalk = 290;                 // steps of a room where he walks, the way through its door with them

// --- What a shader reads ---------------------------------------------------------------------------------------------

bool counts_reads = false;

// The same shader in the language of an OpenGL that can count: each texture that a pixel reads adds one. What a branch leaves out costs
// nothing and is not counted. Nor does a pixel that lies behind something in the canvas already: a graphics processor asks for the depth first, but not before a
// shader that counts, so that one asks by itself (copy_depth).
std::string counting(std::string text) {
    const auto replace = [&](const std::string& old, const std::string& with) {
        for (size_t at = text.find(old); at != std::string::npos; at = text.find(old, at + with.size())) text.replace(at, old.size(), with);
    };
    replace("GL_OES_standard_derivatives", "DERIVATIVES");
    replace("#version 100\n", "#version 430 compatibility\n#define DERIVATIVES\n");
    if (text.find("gl_FragColor") == std::string::npos) return text;
    const std::string kLast = "enable\n#endif\n";
    const std::string kMain = "void main() {";
    if (const size_t main = text.rfind(kMain); main != std::string::npos) text.insert(main + kMain.size(), "\n    if (lies_behind()) discard;");
    const size_t extension = text.find(kLast), at = extension != std::string::npos ? extension + kLast.size() : text.find('\n', text.find("// ")) + 1;
    return text.insert(at, "layout(binding = 0, offset = 0) uniform atomic_uint reads_done;\n"
                           "vec4 counted(sampler2D canvas, vec2 at) { atomicCounterIncrement(reads_done); return texture2D(canvas, at); }\n"
                           "vec4 counted(sampler2D canvas, vec2 at, float blur) { atomicCounterIncrement(reads_done); return texture2D(canvas, at, blur); }\n"
                           "layout(binding = 15) uniform sampler2DRect depth_before;\n"
                           "bool lies_behind() { return textureSize(depth_before).x > 1 && gl_FragCoord.z > texelFetch(depth_before, ivec2(gl_FragCoord.xy)).r + 1e-6; }\n"
                           "#define texture2D counted\n");
}

// --- What OpenGL is asked for ----------------------------------------------------------------------------------------

std::map<uint32_t, std::string> shaders, programs;  // their names

struct Pixels {
    uint64_t filled = 0, reads = 0, corners = 0;
    int draws = 0;
};

// Counts what is drawn between begin() and end(), for each framebuffer and program.
struct Counter {
    struct Work {
        int draws = 0, clears = 0, entered = 0, entered_again = 0;
        std::map<uint32_t, Pixels> pixels;    // by program
    };
    std::map<uint32_t, Work> work;            // by framebuffer
    uint32_t framebuffer = 0, program = 0;
    bool counting = false, fresh = false;
    struct Asked {
        uint32_t query, framebuffer, program;
    };
    std::vector<Asked> asked;
    std::vector<uint16_t> order;              // of the corners in this draw: six for each quad, and the first four are its own
} counter;

using Generate = void (*)(int, uint32_t*);
using BeginQuery = void (*)(uint32_t, uint32_t);
using EndQuery = void (*)(uint32_t);
using QueryResult = void (*)(uint32_t, uint32_t, uint64_t*);
using BindRange = void (*)(uint32_t, uint32_t, uint32_t, intptr_t, intptr_t);
using BindBuffer = void (*)(uint32_t, uint32_t);
using FillBuffer = void (*)(uint32_t, intptr_t, const void*, uint32_t);
using ReadBuffer = void (*)(uint32_t, intptr_t, intptr_t, void*);
using MemoryBarrier = void (*)(uint32_t);
using IsEnabled = uint8_t (*)(uint32_t);
using GetIntegers = void (*)(uint32_t, int*);
using ActiveTexture = void (*)(uint32_t);
using BindTexture = void (*)(uint32_t, uint32_t);
using TextureNumber = void (*)(uint32_t, uint32_t, int);
using TextureImage = void (*)(uint32_t, int, int, int, int, int, uint32_t, uint32_t, const void*);
using CopyToTexture = void (*)(uint32_t, int, int, int, int, int, int, int);
Generate generate_queries, delete_queries;
BeginQuery begin_query;
EndQuery end_query;
QueryResult query_result;
BindRange bind_range;
BindBuffer bind_buffer;
FillBuffer fill_buffer;
ReadBuffer buffer_part;
MemoryBarrier memory_barrier;
IsEnabled is_enabled;
GetIntegers get_integers;
ActiveTexture active_texture;
BindTexture bind_texture;
TextureNumber texture_number;
TextureImage texture_image;
CopyToTexture copy_to_texture;

// Every draw of a picture has a number in this buffer, for what its pixels read.
constexpr uint32_t kCounters = 0x92C0;  // GL_ATOMIC_COUNTER_BUFFER
constexpr size_t kMostDraws = 4096;
uint32_t reads_done = 0;

// How far away everything on the canvas is before something is drawn there, or nothing if that asks for no depth. It is a rectangle and no usual texture: the engine
// counts those of a shader and refuses one that has more than an OpenGL ES 2 must have (draw/shader.cpp), and this one is not the shader's.
constexpr uint32_t kRectangle = 0x84F5;
struct DepthBefore {
    uint32_t copy = 0, none = 0;
    int width = 0, height = 0;
} depth_before;

void copy_depth() {
    constexpr uint32_t kDepths = 0x1902, kOwn = 0x84C0 + 15;  // GL_DEPTH_COMPONENT, GL_TEXTURE15
    int active = 0, view[4] = {};
    get_integers(0x84E0, &active);  // GL_ACTIVE_TEXTURE
    active_texture(kOwn);
    if (is_enabled(0x0B71)) {       // GL_DEPTH_TEST
        get_integers(0x0BA2, view);  // GL_VIEWPORT
        bind_texture(kRectangle, depth_before.copy);
        if (view[2] != depth_before.width || view[3] != depth_before.height) {
            depth_before.width = view[2], depth_before.height = view[3];
            texture_image(kRectangle, 0, kDepths, view[2], view[3], 0, kDepths, 0x1405, nullptr);
        }
        copy_to_texture(kRectangle, 0, 0, 0, 0, 0, view[2], view[3]);
    } else {
        bind_texture(kRectangle, depth_before.none);
    }
    active_texture(static_cast<uint32_t>(active));
}

void clear_counters() {
    const std::vector<uint32_t> nothing(kMostDraws);
    bind_buffer(kCounters, reads_done);
    fill_buffer(kCounters, kMostDraws * 4, nothing.data(), 0x88E9);  // GL_DYNAMIC_READ
}

bool find_counters() {
    const auto find = [](auto& function, const char* name) { return (function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(test::find_function(name))) != nullptr; };
    Generate generate_buffers, generate_textures;
    if (!find(generate_queries, "glGenQueries") || !find(delete_queries, "glDeleteQueries") || !find(begin_query, "glBeginQuery") ||
        !find(end_query, "glEndQuery") || !find(query_result, "glGetQueryObjectui64v") || !find(bind_range, "glBindBufferRange") ||
        !find(bind_buffer, "glBindBuffer") || !find(fill_buffer, "glBufferData") || !find(buffer_part, "glGetBufferSubData") ||
        !find(memory_barrier, "glMemoryBarrier") || !find(generate_buffers, "glGenBuffers") || !find(is_enabled, "glIsEnabled") || !find(get_integers, "glGetIntegerv") ||
        !find(active_texture, "glActiveTexture") || !find(bind_texture, "glBindTexture") || !find(texture_number, "glTexParameteri") || !find(texture_image, "glTexImage2D") ||
        !find(copy_to_texture, "glCopyTexSubImage2D") || !find(generate_textures, "glGenTextures")) {
        return printf("this OpenGL cannot count\n"), false;
    }
    generate_buffers(1, &reads_done);
    for (uint32_t* const texture : {&depth_before.copy, &depth_before.none}) {
        generate_textures(1, texture);
        bind_texture(kRectangle, *texture);
        for (const uint32_t filter : {0x2800u, 0x2801u}) texture_number(kRectangle, filter, 0x2600);  // GL_NEAREST
        texture_image(kRectangle, 0, 0x1902, 1, 1, 0, 0x1902, 0x1405, nullptr);
    }
    bind_texture(kRectangle, 0);
    return true;
}

OpenGL real;

template <typename Draw>
void count_draw(uint64_t corners, Draw&& draw) {
    if (!counter.counting) return draw();
    Counter::Work& work = counter.work[counter.framebuffer];
    work.pixels[counter.program].corners += corners;
    work.pixels[counter.program].draws++;
    if (counter.fresh) {
        counter.fresh = false;
        work.entered++;
        // Without a clearing first, the graphics processor of a handheld has to load the picture again.
        work.entered_again += work.entered > 1;
    }
    work.draws++;
    uint32_t query;
    generate_queries(1, &query);
    if (counter.asked.size() < kMostDraws) bind_range(kCounters, 0, reads_done, static_cast<intptr_t>(counter.asked.size() * 4), 4);
    if (counts_reads) copy_depth();
    begin_query(0x8914, query);  // GL_SAMPLES_PASSED
    draw();
    end_query(0x8914);
    counter.asked.push_back({query, counter.framebuffer, counter.program});
}

// One that several quads have in common is worked out once. Many chips also work out those between the first and the last one that nobody needs.
uint64_t count_corners(int count, const void* first) {
    if (!counter.counting || count == 0) return 0;
    counter.order.resize(static_cast<size_t>(count));
    buffer_part(0x8893, reinterpret_cast<intptr_t>(first), static_cast<intptr_t>(counter.order.size() * sizeof(uint16_t)), counter.order.data());  // GL_ELEMENT_ARRAY_BUFFER
    const auto [least, most] = std::minmax_element(counter.order.begin(), counter.order.end());
    return static_cast<uint64_t>(*most - *least) + 1;
}

void draw_elements(uint32_t mode, int count, uint32_t type, const void* first) {
    count_draw(count_corners(count, first), [&] { real.DrawElements(mode, count, type, first); });
}
void draw_arrays(uint32_t mode, int first, int count) {
    counter.order.clear();
    count_draw(static_cast<uint64_t>(count), [&] { real.DrawArrays(mode, first, count); });
}
void clear(uint32_t mask) {
    if (counter.counting) {
        counter.work[counter.framebuffer].clears++;
        if (counter.fresh) counter.work[counter.framebuffer].entered++;
        counter.fresh = false;
    }
    // Also in a picture of which nothing else is drawn. A new canvas would keep whatever lay in the memory before, and its shaders would read more or less.
    const bool nothing = std::exchange(test::draw_nothing, false);
    real.Clear(mask);
    test::draw_nothing = nothing;
}
void bind_framebuffer(uint32_t target, uint32_t framebuffer) {
    counter.fresh = counter.fresh || framebuffer != counter.framebuffer;
    counter.framebuffer = framebuffer;
    real.BindFramebuffer(target, framebuffer);
}
void use_program(uint32_t program) {
    counter.program = program;
    real.UseProgram(program);
}
void shader_source(uint32_t shader, int count, const char* const* texts, const int* lengths) {
    const std::string text = counts_reads ? counting(texts[0]) : texts[0];
    const size_t name = text.find("// ") + 3;  // draw/shader.cpp puts it there
    shaders[shader] = text.substr(name, text.find('\n', name) - name);
    const char* const own = text.c_str();
    real.ShaderSource(shader, count, &own, lengths);
}
void attach_shader(uint32_t program, uint32_t shader) {
    programs[program] = shaders[shader];  // the last one is the fragment shader
    real.AttachShader(program, shader);
}

// A line for every target and for every shader that draws on it. `each` is one part of the pictures that were counted.
void print_work(const std::map<uint32_t, Counter::Work>& all, const std::string& of, double each, double screen) {
    for (const auto& [framebuffer, work] : all) {
        printf("  target %u of %s: entered %.1f, again %.3f, %.1f draws, %.1f clears\n", framebuffer, of.c_str(), work.entered * each, work.entered_again * each,
               work.draws * each, work.clears * each);
        for (const auto& [program, pixels] : work.pixels) {
            const double screens = static_cast<double>(pixels.filled) * each / screen, reads = static_cast<double>(pixels.reads) * each / screen;
            printf("    %-24s %6.3f screens, %5.2f reads, %5.1f for each of its pixels, %5.0f corners, %4.1f draws\n", programs[program].c_str(), screens, reads,
                   reads / std::max(screens, 1e-9), static_cast<double>(pixels.corners) * each, pixels.draws * each);
        }
    }
}

void* find(const char* name) {
    void* const found = test::find(name);
#define TAKE_PLACE(function, own) \
    if (std::strcmp(name, "gl" #function) == 0) { \
        real.function = reinterpret_cast<decltype(real.function)>(found); \
        const decltype(real.function) taken = own; \
        return reinterpret_cast<void*>(taken); \
    }
    TAKE_PLACE(DrawElements, draw_elements)
    TAKE_PLACE(DrawArrays, draw_arrays)
    TAKE_PLACE(Clear, clear)
    TAKE_PLACE(BindFramebuffer, bind_framebuffer)
    TAKE_PLACE(UseProgram, use_program)
    TAKE_PLACE(ShaderSource, shader_source)
    TAKE_PLACE(AttachShader, attach_shader)
#undef TAKE_PLACE
    return found;
}

// --- The game --------------------------------------------------------------------------------------------------------

constexpr const char* kViews[] = {"flat", "smallest", "light", "full", "best"};
// So many reads of textures for each pixel of the screen a picture may need in the mean (docs/VIEW.md, "What it costs"). 0: no limit.
constexpr double kMostReads[] = {0, 17, 26, 85, 0};
constexpr double kMostOfPlace[] = {0, 14, 26, 85, 0};  // and at every moment of the title and of the way from there into the game
constexpr int kLimitWidth = 640, kLimitHeight = 480;  // on such a screen or a larger one

struct Cost {
    double targets = 0, entered_again = 0, reads = 0, most = 0, most_of_game = 0;  // the last one: in its first room, after the way there
};

// In milliseconds: the graphics processor's for a picture, and the other one's for the first pictures in a room that it did not see coming.
struct Times {
    double picture = 0, room = 0, longest = 0;
    double ordinary = 0;  // for the same pictures without HDR, if they were drawn with it
};

struct Given {
    std::string game, folder, floor = "1", room, pack;  // `room`: only this one of it
    std::string time;                                   // of the day in the village, as commands of the stage
    std::string season;                                 // what the scripts call it
    int width = 640, height = 480, quality = 0;         // 0: one after the other
    int64_t stay = kEach;
    bool coarse = false, snows = false, bright = false, behind = false, walks = false, edges = false, sight = false;
    int only = -1;  // this quality
};

struct Tour : TestEngine {
    int64_t first = kFirst, last = kFirst + 400, stay = kEach;
    bool every_room = false;  // it goes through all of them, one every so many steps
    bool is_way = false;      // the title or the flight, where every moment is another one
    bool has_flown = false;   // so when the passage is over it is only the game that is drawn
    bool is_bright = false;   // drawn as for a display with HDR
    bool walks = false;       // he goes about, and every picture is counted

    bool start(const Given& given);
    bool open_game(const Given& given);
    int count_rooms();
    bool step(int64_t number);
    void draw();
    void set_view(int view);
    void set_light(bool bright);
    uint64_t time_picture();
    Times measure_time(int view);
    Cost measure_work(int view, double screen, const Times& times, bool each_shader);
    std::string largest_things() const;
    void finish(int view);
    void stop();
    std::string walk_through(const Given& given);
};

bool is_place(const Given& given) { return given.floor == "title" || given.floor == "flight"; }

// In every room he goes to all four sides, a wall or not, and then through an open door as `same` does it. Nobody can hurt him.
std::string Tour::walk_through(const Given& given) {
    constexpr int kUp = 12, kDown = 13, kLeft = 14, kRight = 15, kMostRooms = 50;
    constexpr ScriptedPress kWays[] = {{4, kRight, 44}, {44, kDown, 84}, {84, kLeft, 144}, {144, kUp, 204}};
    std::vector<ScriptedPress> presses;
    std::string commands = std::to_string(kFirst) + " safe\n";
    for (int i = 0; i < (given.room.empty() ? kMostRooms : 1); i++) {
        const int64_t begin = kFirst + i * kWalk;
        const auto at = [&](int64_t after, const std::string& command) { commands += std::to_string(begin + after) + " " + command + "\n"; };
        for (const ScriptedPress& way : kWays) presses.push_back({begin + way.begin, way.button, begin + way.end});
        at(0, "room " + (given.room.empty() ? std::to_string(i) : given.room));
        at(205, "clear");
        at(206, "doors 0");
        at(207, "leave 12");
    }
    input.controllers.add_script(presses);
    return commands;
}

// Writes down for the stage where the game goes, too. On floor 0 it is the night in front of the castle, first where the game begins and
// then at the gate. In the title nobody presses anything, and for the flight one button leads into the menu, and through it, at once.
bool Tour::open_game(const Given& given) {
    const bool title = is_place(given), night = given.floor == "0";
    const std::string gate = "600 room 1\n606 beside oCastleWallDoor -16 74\n";
    std::string commands;
    if (given.pack.empty() && !title) {
        if (!open(given.game, given.folder, "pictures.droid")) return false;
        load_carved();  // It has no pack.
        commands = night ? "318 seed 7\n" + gate : "200 tour " + given.floor + "\n318 seed 7\n319 enter\n";
        input.controllers.add_script({{5, 12, 11}, {40, 1, 44}, {100, 1, 104}, {165, 1, 169}});
    } else {
#ifdef BEYOND_SCRIPTS
        const bool named = !given.pack.empty();
        if (!(named ? open(given.game, given.folder, given.pack, game_scripts)
                    : open(given.game + "/game", given.folder, program_folder() + "stage/beyond.pack", game_scripts, given.game + "/original/game.droid"))) return false;
#else
        return printf("this program has no scripts\n"), false;
#endif
        if (given.floor == "flight") input.controllers.add_script({{130, 1, 132}, {180, 1, 182}, {230, 1, 232}});
        // Always the same strokes of lightning and the same ways of all enemies, so that one state of the program can be compared with another.
        if (given.edges) {
            commands = "1 day 5 10 12\n";
            if (given.sight) commands += "1 bare\n";
            commands += "2 play 0\n";
            if (!night) commands += "16 floor " + given.floor + "\n";
            commands += "200 safe\n";
        } else {
            commands = "1 seed 7\n" + given.time;
            if (!title) commands += "2 play 0\n" + (night ? "318 seed 7\n" + gate : "16 floor " + given.floor + "\n318 seed 7\n");
        }
        if (given.behind) commands += "150 set global NovaCamera 1\n";
        if (given.walks) commands += walk_through(given);
        else if (!given.room.empty()) commands += std::to_string(kFirst) + " room " + given.room + "\n";
        // Where he looks from behind the player, as soon as he stands there
        const auto look = [&](int time) {
            constexpr int kAfter = 2, kTurn = 90;
            if (given.behind) commands += std::to_string(kFirst + time * given.stay + kAfter) + " set global NovaThirdTurn " + std::to_string(time % 4 * kTurn) + "\n";
        };
        for (int i = 0; i < kPlaces && !given.room.empty() && !given.walks; i++) {
            commands += std::to_string(kFirst + i * given.stay + 1) + " place " + std::to_string(128 + i % 3 * 128) + " " + std::to_string(128 + i / 3 * 128) + "\n";
            look(i);
        }
        constexpr int kRooms = 64;  // the largest floor fills the whole eight by eight grid
        for (int room = 0; room < kRooms && !title && (!night || given.edges) && !given.walks && given.room.empty(); room++) {
            commands += std::to_string(kFirst + room * given.stay) + " room " + std::to_string(room) + "\n";
            look(room);
        }
    }
    std::string error;
    for (const char* const left : {"Users", "nova-menu.ini"}) files.remove(left, error);  // by the last tour, or this one would see another floor
    return files.write("nova-stage.txt", {reinterpret_cast<const uint8_t*>(commands.data()), commands.size()}, error) || (printf("%s\n", error.c_str()), false);
}

bool Tour::start(const Given& given) {
    const bool title = is_way = is_place(given);
    stay = given.stay;
    if (title) first = given.floor == "title" ? 200 : 140, last = given.floor == "title" ? 1000 : 540;
    std::string error;
    if (!open_game(given)) return false;
    if (!drawing.start(engine->game, find, error, true)) return printf("%s\n", error.c_str()), false;
    input.start(false);
    if (given.coarse) engine->hd_view.choice.keep_scale(kCoarseSteps);
    engine->picture.start(given.width, given.height);
    is_bright = given.bright;
    engine->hd_view.shaders().want_bright(is_bright);
    window.show_game_in({0, 0, given.width, given.height});
    engine->world.start();
    if (given.snows) engine->scripts.globals().set("NovaSnow", 1);
    if (!given.season.empty()) engine->scripts.globals().set(given.season.c_str(), 0.6);
    for (int64_t number = 0; number < first; number++) {
        test::draw_nothing = number < first - 5 && !title && !given.sight;  // its place is made while nobody sees anything yet
        if (step(number)) draw();
    }
    every_room = !given.pack.empty() && (given.floor != "0" || given.edges) && !title;
    if (every_room) last = kFirst + (given.room.empty() ? count_rooms() : kPlaces) * given.stay;
    walks = given.walks;
    if (walks) last = kFirst + (given.room.empty() ? count_rooms() : 1) * kWalk;
    return true;
}

int Tour::count_rooms() {
    const Value level = engine->scripts.globals().get("Level");
    const int rooms = level.structure() ? static_cast<int>(level.structure()->get("RoomCount").real()) : 0;
    check(rooms > 0, "the floor has rooms");
    return rooms;
}

// As the program does it (app/play.cpp)
bool Tour::step(int64_t number) {
    input.begin_step(number);
    clock.begin_step(0);
    engine->passage.step();
    has_flown = has_flown || engine->passage.is_on();
    return engine->passage.game() == Passage::kStandsStill || engine->world.step();
}

void Tour::draw() {
    HdView& view = engine->hd_view;
    engine->picture.set_bright(view.shaders().are_bright() && (view.on() || engine->vista.is_open()));
    engine->passage.before();
    if (engine->passage.game() == Passage::kGoesOn) engine->picture.draw(clock.microseconds());
    engine->passage.over(window.width(), window.height());
}

// What the rooms around an eye behind the player have most quads of: their scenery, and the largest whole things (view/wholes.h) with the place of each
std::string Tour::largest_things() const {
    constexpr size_t kMost = 14;
    struct Thing {
        uint32_t quads;
        std::string what;
    };
    std::vector<Thing> all;
    std::string text;
    engine->hd_view.rooms().each([&](const RoomModel& room) {
        uint32_t kinds[Props::kKinds] = {};
        for (const Props::Whole& whole : room.props.wholes) {
            uint32_t quads = 0;
            for (uint32_t i = whole.first; i < whole.first + whole.count; i++) quads += room.props.quads[i].count, kinds[room.props.quads[i].kind] += room.props.quads[i].count;
            const auto number = [](float value) { return std::to_string(static_cast<int>(value)); };
            const Rectangle& place = whole.place;
            all.push_back({quads, std::to_string(room.index) + " at " + number(place.left - static_cast<float>(room.left)) + "," + number(place.top - static_cast<float>(room.top)) + " " +
                                      number(place.right - place.left) + "x" + number(place.bottom - place.top) + "x" + number(whole.high - whole.low)});
        }
        text += " room " + std::to_string(room.index);
        for (const uint32_t kind : kinds) text += " " + std::to_string(kind);
    });
    std::sort(all.begin(), all.end(), [](const Thing& one, const Thing& other) { return one.quads > other.quads; });
    for (size_t i = 0; i < std::min(all.size(), kMost); i++) text += "\n      " + std::to_string(all[i].quads) + " in " + all[i].what;
    return text;
}

// 0 for the flat one, otherwise the quality.
void Tour::set_view(int view) {
    engine->scripts.globals().set("NovaHDView", view > 0 ? 1 : 0);
    engine->scripts.globals().set("NovaHDQuality", view);
}

// Two pictures later everything for it is there.
void Tour::set_light(bool bright) {
    engine->hd_view.shaders().want_bright(bright);
    for (int i = 0; i < 2; i++) draw();
}

// How long the graphics processor works on a picture. A few come before, because it gets faster while it has much to do.
uint64_t Tour::time_picture() {
    constexpr int kPictures = 12;
    uint64_t times[kPictures];
    for (uint64_t& time : times) {
        uint32_t query;
        generate_queries(1, &query);
        begin_query(0x88BF, query);  // GL_TIME_ELAPSED
        draw();
        end_query(0x88BF);
        query_result(query, 0x8866, &time);  // GL_QUERY_RESULT
        delete_queries(1, &query);
    }
    std::sort(times, times + kPictures);
    return times[kPictures / 3];
}

// The first pictures in every room are not drawn, so their time is that of its model and of what is worked out for each picture.
Times Tour::measure_time(int view) {
    set_view(view);
    uint64_t nanoseconds = 0, ordinary = 0;
    int pictures = 0;
    std::vector<double> rooms;
    for (int64_t number = first; number < last; number++) {
        if (!step(number)) continue;
        const int64_t after = (number - first) % stay;
        test::draw_nothing = after < 4;
        if (after == stay - kEach / 2 - 1) {
            nanoseconds += time_picture(), pictures++;
            if (is_bright) set_light(false), ordinary += time_picture(), set_light(true);
        }
        const std::clock_t before = std::clock();  // only what this program works, however busy the computer is
        draw();
        const double took = static_cast<double>(std::clock() - before) * 1000 / CLOCKS_PER_SEC;
        if (every_room && after == 0 && number > first) rooms.push_back(took);  // the very first picture makes much more ready
        else if (!rooms.empty() && after < 4) rooms.back() = std::max(rooms.back(), took);
    }
    Times times;
    times.picture = static_cast<double>(nanoseconds) / std::max(pictures, 1) / 1e6;
    times.ordinary = static_cast<double>(ordinary) / std::max(pictures, 1) / 1e6;
    for (const double took : rooms) times.room += took / static_cast<double>(rooms.size()), times.longest = std::max(times.longest, took);
    return times;
}

Cost Tour::measure_work(int view, double screen, const Times& times, bool each_shader) {
    struct Room {
        double reads = 0, most = 0;
        int pictures = 0, over = 0;
        int64_t at = 0;
    };
    std::vector<Room> rooms(walks ? static_cast<size_t>((last - first) / kWalk) : 0);
    set_view(view);
    std::map<uint32_t, Counter::Work> all, worst;
    std::map<std::string, int> functions;
    const std::string of = std::string("the ") + kViews[view] + " view";
    int pictures = 0, calls = 0;
    int64_t most_at = 0;
    std::string largest;
    uint64_t most = 0, most_of_game = 0, most_corners = 0;
    for (int64_t number = first; number < last; number++) {
        if (!step(number)) continue;
        // Every picture is drawn, because some canvases stay as they are from one to the next. The others count into the last counter that was used.
        const bool counts = number % 20 == 10;  // asking for the pixels takes long
        const bool is_counted = walks || (counts && (is_way || (number - first) % stay >= stay - kEach));  // where it stays for longer, only at the end
        if (is_counted) clear_counters();
        test::forget_calls();
        counter.counting = is_counted;
        counter.fresh = true;
        counter.work.clear();
        draw();
        if (!is_counted) continue;
        counter.counting = false;
        calls += test::total_calls();
        for (const auto& [name, called] : test::calls) functions[name] += called;
        pictures++;
        uint32_t reads[kMostDraws];
        memory_barrier(0x200);  // GL_BUFFER_UPDATE_BARRIER_BIT
        buffer_part(kCounters, 0, sizeof reads, reads);
        uint64_t together = 0;
        for (size_t i = 0; i < std::min(counter.asked.size(), kMostDraws); i++) {
            Counter::Asked& asked = counter.asked[i];
            uint64_t filled = 0;
            query_result(asked.query, 0x8866, &filled);  // GL_QUERY_RESULT
            Pixels& pixels = counter.work[asked.framebuffer].pixels[asked.program];
            pixels.filled += filled, pixels.reads += reads[i], together += reads[i];
            delete_queries(1, &asked.query);
        }
        // The game's own picture has its own limit, also while the last one of the way there fades over it.
        if (has_flown && engine->passage.game() == Passage::kGoesOn) most_of_game = std::max(most_of_game, together);
        else if (together > most) most = together, most_at = number, worst = counter.work;
        counter.asked.clear();
        if (walks) {
            Room& room = rooms[static_cast<size_t>((number - first) / kWalk)];
            const double read = static_cast<double>(together) / screen;
            room.pictures++, room.reads += read, room.over += kMostReads[view] > 0 && read > kMostReads[view];
            if (read > room.most) room.most = read, room.at = (number - first) % kWalk;
        }
        uint64_t corners = 0;
        for (const auto& [framebuffer, work] : counter.work) {
            Counter::Work& sum = all[framebuffer];
            if (each_shader && work.entered_again) printf("  step %d: target %u of %s is entered %d times\n", static_cast<int>(number), framebuffer, of.c_str(), work.entered);
            sum.draws += work.draws, sum.clears += work.clears, sum.entered += work.entered, sum.entered_again += work.entered_again;
            for (const auto& [program, pixels] : work.pixels) {
                Pixels& own = sum.pixels[program];
                own.filled += pixels.filled, own.reads += pixels.reads, own.corners += pixels.corners, own.draws += pixels.draws;
                corners += pixels.corners;
            }
        }
        if (corners > most_corners) most_corners = corners, largest = each_shader ? largest_things() : std::string();
        if (each_shader) printf("  step %d of %s: %.1f reads for a pixel of the screen, %.0f corners\n", static_cast<int>(number), of.c_str(), static_cast<double>(together) / screen, static_cast<double>(corners));
    }
    const double each = 1.0 / std::max(pictures, 1);
    for (const Room& room : rooms) {
        printf("  %s, walk %d: %4.1f reads for a pixel of the screen, never more than %4.1f (%d steps after it began), %d of %d pictures read too much\n", of.c_str(),
               static_cast<int>(&room - rooms.data()), room.reads / std::max(room.pictures, 1), room.most, static_cast<int>(room.at), room.over, room.pictures);
    }
    if (each_shader) {
        print_work(worst, of + " in step " + std::to_string(most_at), 1, screen);
        print_work(all, of, each, screen);
        printf("  most corners of %s:%s\n", of.c_str(), largest.c_str());
        printf("  calls of %s:", of.c_str());
        for (const auto& [name, called] : functions) {
            if (called >= pictures) printf(" %s %.0f", name.c_str(), called * each);
        }
        printf("\n");
    }
    Counter::Work sum;
    double filled = 0, read = 0, corners = 0;
    for (const auto& [framebuffer, work] : all) {
        for (const auto& [program, pixels] : work.pixels) {
            filled += static_cast<double>(pixels.filled) * each / screen;
            read += static_cast<double>(pixels.reads) * each / screen;
            corners += static_cast<double>(pixels.corners) * each;
        }
        sum.draws += work.draws, sum.entered += work.entered, sum.entered_again += work.entered_again;
    }
    printf("%-9s %4.0f calls, %4.1f targets, %5.3f again, %5.1f draws, %5.0f corners, never more than %5.0f, %5.2f screens filled, %5.1f reads for a pixel of the screen, never more than %5.1f (step %d), %.3f ms",
           kViews[view], calls * each, sum.entered * each, sum.entered_again * each, sum.draws * each, corners, static_cast<double>(most_corners), filled, read,
           static_cast<double>(most) / screen, static_cast<int>(most_at), times.picture);
    if (is_bright) printf(", %.3f without HDR", times.ordinary);
    if (every_room) printf(". A new room: %.1f ms, at most %.1f", times.room, times.longest);
    printf("\n");
    return {sum.entered * each, sum.entered_again * each, read, static_cast<double>(most) / screen, static_cast<double>(most_of_game) / screen};
}

void Tour::finish(int view) {
    const Graphics& graphics = drawing.graphics;
    const auto look_at = [&](std::initializer_list<int> views) {
        for (const int one : views) {
            set_view(one);
            draw();
        }
    };
    look_at({0, view, 0});  // twice, because the game's maps of tiles keep the parts that each view asks for
    const size_t surfaces = graphics.count_surfaces(), blocks = graphics.count_blocks();
    look_at({view, 0});
    const std::string left = " (" + std::to_string(graphics.count_surfaces()) + " canvases after " + std::to_string(surfaces) + ", " +
                             std::to_string(graphics.count_blocks()) + " blocks after " + std::to_string(blocks) + ")";
    check(graphics.count_surfaces() == surfaces && graphics.count_blocks() == blocks, std::string(kViews[view]) + " leaves something behind" + left);
    // A phone that is turned round and back, twice, because some canvases are only made when they are needed.
    set_view(view);
    const int width = window.width(), height = window.height();
    size_t open_surfaces = 0;
    for (const bool again : {false, true}) {
        for (const bool turned : {true, false}) {
            window.show_game_in({0, 0, turned ? height : width, turned ? width : height});
            engine->picture.set_window(window.width(), window.height());
            if (step(last)) draw();
            draw();
        }
        if (again) check(graphics.count_surfaces() == open_surfaces, std::string(kViews[view]) + " leaves something behind when the window has another shape");
        open_surfaces = graphics.count_surfaces();
    }
    check(!engine->world.ended() && graphics.target_count() == 0, "the game goes on");
    stop();
}

void Tour::stop() {
    engine->world.stop();
    engine->picture.stop();
    engine.reset();
    drawing.stop();
    input.stop();
}

}  // namespace

int main(int count, char** arguments) {
    open_models();
    if (count < 3) return printf("test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [PACK] [shaders] [software] [coarse] [snow] [hour=HOUR] [shower=HOUR] [hdr] [behind] [edges | sight]\n"), 0;
    Given given;
    given.game = arguments[1], given.folder = arguments[2];
    if (count > 3) given.floor = arguments[3];
    if (const size_t end = given.floor.find(':'); end != std::string::npos) given.room = given.floor.substr(end + 1), given.floor.resize(end);
    if (count > 5) given.width = atoi(arguments[4]), given.height = atoi(arguments[5]);
    bool shaders = false, software = false;
    for (int i = 6; i < count; i++) {
        const std::string word = arguments[i];
        if (word == "shaders") shaders = true;
        else if (word == "software") software = true;
        else if (word == "coarse") given.coarse = true;
        else if (word == "snow") given.snows = true;
        else if (word == "hdr") given.bright = true;
        else if (word == "sight") given.sight = given.edges = given.behind = true;
        else if (word == "edges") given.edges = given.behind = true;
        else if (word == "behind") given.behind = true;
        else if (word == "settled") given.stay = kSettled;
        else if (word.compare(0, 8, "quality=") == 0) given.quality = atoi(word.c_str() + 8);
        else if (word.compare(0, 5, "hour=") == 0) given.time = "1 hour " + word.substr(5) + "\n";
        else if (word.compare(0, 7, "shower=") == 0) given.time = "1 shower " + word.substr(7) + "\n1 hour " + word.substr(7) + ".25\n";
        else if (word.compare(0, 4, "Nova") == 0) given.season = word;
        else if (word == "walk") given.walks = true;
        else if (word.compare(0, 5, "only=") == 0) given.only = atoi(word.c_str() + 5);
        else if (word.size() > 5 && word.compare(word.size() - 5, 5, ".pack") == 0) given.pack = word;
    }
    if (!test::open_context(given.width, given.height, true, software) || (!given.edges && !find_counters())) return 1;
    if (given.edges) {
        if (given.pack.empty() || !given.room.empty() || given.walks || is_place(given)) return printf("edges needs one floor and a staging pack\n"), 1;
        Tour tour;
        edges::examples();
        if (given.sight) edges::sight_examples();
        tour.options.seed = 6;
        if (!tour.start(given)) return 1;
        constexpr int kView = 3;
        tour.set_view(kView);
        for (int64_t n = tour.first; n < tour.last; n++) {
            const bool sample = (n - tour.first + 1) % tour.stay == 0;
            test::draw_nothing = !sample && !given.sight;
            if (tour.step(n)) tour.draw();
            if (!sample) continue;
            const RoomModel* room = tour.engine->hd_view.rooms().current();
            const int index = static_cast<int>((n - tour.first) / tour.stay);
            World& world = tour.engine->world;
            if (room && room->index != index && edges::unbuilt(world, index)) {
                std::printf("unbuilt %d %d\n", room->floor, index);
                continue;
            }
            const bool ready = room && room->index == index && room->floor == std::atoi(given.floor.c_str()) && room->around;
            check(ready, "built room " + std::to_string(index) + " from behind the player");
            if (!ready) continue;
            std::vector<edges::Strip> strips;
            edges::survey(world, tour.engine->hd_view.rooms(), *room, given.sight ? &strips : nullptr);
            if (!strips.empty()) edges::look(tour, *room, strips, given.width, given.height);
        }
        tour.stop();
        test::close_context();
        return result();
    }
    const double screen = static_cast<double>(given.width) * given.height;
    Cost flat;
    for (int view = 0; view <= (given.coarse ? 1 : kQualities); view++) {
        if (given.only >= 0 && view != given.only) continue;
        if (view > 0 && given.quality > 0 && view != given.quality) continue;
        const std::string name = std::string("the ") + kViews[view] + " view ";
        Times times;
        for (const bool counts : {false, true}) {
            if (given.walks && !counts) continue;
            counts_reads = counts;
            Tour tour;
            if (!tour.start(given)) return 1;
            if (counts) {
                const Cost cost = tour.measure_work(view, screen, times, shaders);
                if (view == 0) flat = cost;  // some rooms of the game itself do that
                constexpr double kFewest = 8;
                check(view == 0 || cost.targets > kFewest, name + "is not there");
                const double may_again = is_place(given) ? 0 : flat.entered_again;  // the title is the same one in the flat view
                check(given.only >= 0 || cost.entered_again <= may_again + 0.01, name + "enters a target twice in a picture");
                const double may = is_place(given) ? kMostOfPlace[view] : kMostReads[view], reads = is_place(given) || given.walks ? cost.most : cost.reads;
                const bool is_right = reads <= may && cost.most_of_game <= kMostReads[view];
                check(may == 0 || is_right || given.bright || given.behind || screen < kLimitWidth * kLimitHeight, name + "reads more than it may");
            } else {
                times = tour.measure_time(view);
            }
            tour.finish(view);
        }
    }
    test::close_context();
    return result();
}
