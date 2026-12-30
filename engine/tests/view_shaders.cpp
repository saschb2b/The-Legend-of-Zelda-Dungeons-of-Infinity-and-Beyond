// Whether OpenGL ES 2 takes every shader of the HD-2D view in every quality, also on a graphics processor that can do no more than
// it must. What a refused shader should draw is only missing in the picture, with a line in the log.
//
//   test_view_shaders [REFERENCE] [old]
//
// REFERENCE is the folder that docs/TESTS.md describes. Without it one shader is left out, which holds one of the game's own. `old` does the same
// with a normal OpenGL 2.1 that does not know the language of OpenGL ES, as on macOS (OpenGL::takes_es_shaders). Mesa plays it.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "core/stopwatch.h"
#include "data/game.h"
#include "draw/drawing.h"
#include "draw_context.h"
#include "shares_of_lamps.h"
#include "system_checks.h"
#include "view/corner_light.h"
#include "view/heights.h"
#include "view/horizon.h"
#include "view/kinds.h"
#include "view/lighting.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/roofs.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/solids.h"
#include "view/storey_colours.h"
#include "view/stone_shaders.h"
#include "view/wall_courses.h"

using namespace beyond;

namespace {

// The words of a shader without comments and without what its `#ifdef`s leave out.
std::vector<std::string> words_of(std::string_view text) {
    std::vector<std::string> words;
    std::set<std::string> known = {"GL_FRAGMENT_PRECISION_HIGH", "GL_OES_standard_derivatives"};
    std::vector<bool> open = {true};
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        line = line.substr(0, line.find("//"));
        std::vector<std::string> here;
        bool goes_on = false;
        for (const char letter : line) {
            const bool is_part = std::isalnum(static_cast<unsigned char>(letter)) || letter == '_' || letter == '#';
            if (is_part && goes_on) here.back() += letter;
            else if (letter != ' ') here.emplace_back(1, letter);
            goes_on = is_part;
        }
        if (here.empty()) continue;
        if (here[0] == "#ifdef" || here[0] == "#ifndef") open.push_back(open.back() && (known.count(here[1]) > 0) == (here[0] == "#ifdef"));
        else if (here[0] == "#else") open.back() = !open.back() && open[open.size() - 2];
        else if (here[0] == "#endif") open.pop_back();
        else if (here[0] == "#define" && open.back()) known.insert(here[1]);
        if (open.back() && here[0][0] != '#') words.insert(words.end(), here.begin(), here.end());
    }
    return words;
}

// How many rows of four numbers go from the corners to the pixels.
int count_varyings(const std::vector<std::string>& words) {
    int rows = 0, pairs = 0, singles = 0;
    for (size_t i = 0; i + 1 < words.size(); i++) {
        if (words[i] != "varying") continue;
        const std::string& type = words[i + 1];
        for (size_t next = i + 2; next < words.size(); next += 2) {
            if (type == "vec4") rows++;
            else if (type == "vec3") rows++, singles--;  // there is room for a single number beside it
            else if (type == "vec2") pairs++;
            else singles++;
            if (words[next + 1] != ",") break;
        }
    }
    return rows + (std::max(singles, 0) + 2 * pairs + 3) / 4;
}

int count_textures(const std::vector<std::string>& words) {
    std::set<std::string> read;
    for (size_t i = 0; i + 2 < words.size(); i++) {
        if (words[i] == "texture2D") read.insert(words[i + 2]);
    }
    return static_cast<int>(read.size());
}

// And how many the values take at least that are the same for all corners.
int count_uniforms(const std::vector<std::string>& words) {
    int rows = 0, pairs = 0, singles = 0;
    for (size_t i = 0; i + 1 < words.size(); i++) {
        if (words[i] != "uniform") continue;
        const std::string& type = words[i + 1];
        for (size_t next = i + 2; next + 1 < words.size() && words[next] != ";";) {
            int many = 1;
            if (words[++next] == "[") {
                while (words[++next] != "]") many *= words[next] == "*" ? 1 : words[next] == "MATTERS" ? Matter::kKinds : std::atoi(words[next].c_str());
                next++;
            }
            if (type == "mat4") rows += 4 * many;
            else if (type == "vec4") rows += many;
            else if (type == "vec3") rows += many, singles -= many;
            else if (type == "vec2") pairs += many;
            else if (type != "sampler2D") singles += many;
            if (words[next] == ",") next++;
        }
    }
    return rows + (std::max(singles, 0) + 2 * pairs + 3) / 4;
}

// Whoever draws in the two best qualities has room for more of those.
constexpr int most_uniforms(Quality quality) { return is_full(quality) ? 224 : 128; }

void test_shader(Graphics& graphics, int shader, const std::string& name, int most = 128) {
    check(graphics.shader_works(shader), name + " is refused");
    const std::vector<std::string> corners = words_of(graphics.vertex_text(shader)), pixels = words_of(graphics.fragment_text(shader));
    // No OpenGL ES 2 may have less than these, and some have no more.
    const int varyings = count_varyings(corners), textures = count_textures(pixels), uniforms = count_uniforms(corners);
    check(varyings <= 8, name + " has " + std::to_string(varyings) + " varyings");
    check(uniforms <= most, name + " has " + std::to_string(uniforms) + " rows of uniforms for its corners");
    check(textures <= 8, name + " reads " + std::to_string(textures) + " textures");
    // A driver says nothing if one reads past the end of a list, and gives whatever lies there.
    for (size_t i = 0; i + 6 < corners.size(); i++) {
        if (corners[i] != "uniform" || (corners[i + 2] != "Surfaces" && corners[i + 2] != "Families" && corners[i + 2] != "Shining")) continue;
        const std::string size = corners[i + 4] + corners[i + 5] + corners[i + 6];
        check(corners[i + 2] == "Surfaces" ? size == "2*MATTERS" : corners[i + 4] == "MATTERS", name + ": " + corners[i + 2] + " has no place for some matters");
        check(graphics.vertex_text(shader).find("#define MATTERS " + std::to_string(Matter::kKinds) + "\n") != std::string_view::npos, name + " does not know how many matters there are");
    }
}

void test_quality(Graphics& graphics, Quality quality, bool around) {
    ShaderSet shaders(graphics);
    shaders.go_around(around);
    shaders.choose(quality);
    const std::string name = " of quality " + std::to_string(static_cast<int>(quality) + 1) + (around ? " behind him" : "");
    const auto test_outside = [&] {
        const int relief = shaders[ShaderSet::kRelief], body = shaders[ShaderSet::kBody];
        shaders.without_windows(true);
        for (const auto kind : {ShaderSet::kRelief, ShaderSet::kBody}) {
            const int shader = shaders[kind];
            check((shader != (kind == ShaderSet::kRelief ? relief : body)) == is_full(quality), "only the two higher qualities have others outside" + name);
            check((graphics.fragment_text(shader).find("const vec4 Pane") != std::string_view::npos) == is_full(quality), "outside no windows let light through" + name);
            check((graphics.fragment_text(shader).find("uniform float CutAt;") != std::string_view::npos) == around, "also outside the eye behind him cuts things away" + name);
        }
        shaders.without_windows(false);
        check(relief == shaders[ShaderSet::kRelief] && body == shaders[ShaderSet::kBody], "the next room can have windows" + name);
    };
    test_outside();
    std::vector<int> ordinary;
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) {
        const int shader = ordinary.emplace_back(shaders[static_cast<ShaderSet::Kind>(kind)]);
        if (shader < 0) continue;
        test_shader(graphics, shader, "shader " + std::to_string(kind) + name, most_uniforms(quality));
        check(graphics.fragment_text(shader).find("#define HDR") == std::string_view::npos, "shader " + std::to_string(kind) + name + " is made for a display without HDR");
        const bool knows = graphics.fragment_text(shader).find("uniform float CutAt;") != std::string_view::npos || graphics.vertex_text(shader).find("uniform vec4 LeanLow;") != std::string_view::npos;
        check(around || !knows, "shader " + std::to_string(kind) + name + " has nothing in it that only an eye behind him needs");
    }
    check((graphics.fragment_text(shaders[ShaderSet::kRelief]).find("uniform float CutAt;") != std::string_view::npos) == around, "the floors know depths for that eye alone" + name);
    check(graphics.fragment_text(shaders[ShaderSet::kRelief]).find("if (is_trodden())") != std::string_view::npos, "the way through the forest has its own edge, whatever its rooms are like" + name);
    // Whatever stands at a wall leans back with that, or it would be left standing right before the eye. A flame is a card, and TiltedCamera::standing() does so.
    for (const ShaderSet::Kind kind : {ShaderSet::kBody, ShaderSet::kStorey, ShaderSet::kWindow, ShaderSet::kTallWindow, ShaderSet::kWay, ShaderSet::kEmber, ShaderSet::kFairyPool}) {
        if (around && shaders.has(kind)) check(graphics.vertex_text(shaders[kind]).find("leaned(") != std::string_view::npos, "shader " + std::to_string(kind) + name + " leans with the walls");
        check(ShaderSet::leans(kind), "shader " + std::to_string(kind) + " is told how far they lean");
    }
    // Those for a display with HDR. Whatever does not shine is drawn with the same ones.
    shaders.want_bright(true);
    check(shaders.has_other_light() && !shaders.are_bright() && !shaders.ready(quality), "others are needed for HDR" + name);
    shaders.choose(quality);
    check(!shaders.has_other_light() && shaders.are_bright() && shaders.quality() == quality, "and then in use" + name);
    test_outside();
    int others = 0, all = 0;
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) {
        const int shader = shaders[static_cast<ShaderSet::Kind>(kind)];
        all += shader >= 0;
        if (shader < 0 || shader == ordinary[static_cast<size_t>(kind)]) continue;
        others++;
        test_shader(graphics, shader, "shader " + std::to_string(kind) + name + " for HDR", most_uniforms(quality));
    }
    printf("%d of %d shaders%s are others for HDR\n", others, all, name.c_str());
    check(others > 3 && 2 * others < all, "most of them are the same");
    shaders.want_bright(false);
    shaders.choose(quality);
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) check(shaders[static_cast<ShaderSet::Kind>(kind)] == ordinary[static_cast<size_t>(kind)], "without HDR it is the one from before" + name);
}

// The program translates them between the pictures. Then no picture has to wait for one, and none is forgotten.
void test_waiting(Graphics& graphics, Quality quality) {
    ShaderSet shaders(graphics);
    const std::string name = "quality " + std::to_string(static_cast<int>(quality) + 1);
    while (shaders.work()) {}
    check(!shaders.ready(quality), name + ": before somebody asks for it only the pages have theirs");
    int pictures = 1;
    shaders.ask_for(quality, {}, true);
    check(shaders.are_missing(), name + ": then something is missing");
    const auto outside = shaders.for_first_picture();
    shaders.leave_forest(true);
    check(shaders.leaves_forest() && shaders.for_first_picture().size() < outside.size(), name + ": the window can begin with just the title");
    while (shaders.work()) pictures++;
    check(shaders.ready(quality) && shaders.share() == 1, name + ": the title can open while another context still prepares the forest");
    shaders.ask_for_forest(quality, false);
    check(!shaders.leaves_forest() && shaders.are_missing(), name + ": when the flight ends the window takes over any missing outdoor work");
    shaders.ask_for(quality, {}, true);
    shaders.leave_forest(false);
    check(shaders.are_missing(), name + ": without a helper the title prepares the rest too");
    while (shaders.work()) pictures++;
    check(shaders.ready(quality) && shaders.share() == 1, name + ": the title can begin");
    shaders.choose(quality);
    const std::vector<int> rooms = shaders.for_rooms();
    const size_t deferred = is_full(quality) ? 5u : quality == Quality::kSmallest ? 3u : 0u;
    check(rooms.size() == deferred, name + ": only the programs for rooms are left to prepare");
    const auto inside = shaders.all_asked_for(true);
    for (const int shader : rooms) {
        check(std::find(inside.begin(), inside.end(), shader) != inside.end(), name + ": the room drawings before the title include every deferred shader");
    }
    if (is_full(quality)) {
        for (const auto kind : {ShaderSet::kOpenRelief, ShaderSet::kOpenBody}) check(graphics.is_prepared(shaders[kind]), name + ": the grove has its shaders");
        for (const auto kind : {ShaderSet::kRelief, ShaderSet::kBody, ShaderSet::kFairyPool, ShaderSet::kWindow, ShaderSet::kTallWindow}) {
            check(!graphics.is_prepared(shaders[kind]) && std::find(rooms.begin(), rooms.end(), shaders[kind]) != rooms.end(), name + ": the title does not wait for the rooms");
        }
    } else if (quality == Quality::kSmallest) {
        check(graphics.is_prepared(shaders[ShaderSet::kRelief]), name + ": the title has its floor relief shader");
        for (const auto kind : {ShaderSet::kReliefFloorDry, ShaderSet::kReliefWallDry, ShaderSet::kReliefWall}) {
            check(!graphics.is_prepared(shaders[kind]) && std::find(rooms.begin(), rooms.end(), shaders[kind]) != rooms.end(), name + ": the title does not wait for the room relief variants");
        }
    }
    shaders.ask_for_forest(quality, false);
    check(!shaders.are_missing() && shaders.for_rooms() == rooms, name + ": the forest needs no room shaders even without a worker");
    shaders.ask_for(quality);
    check(shaders.are_missing() == (deferred > 0) && shaders.for_rooms() == rooms, name + ": the stairs ask for the same shaders as the title had left for later");
    while (shaders.work()) pictures++;
    check(shaders.ready(quality) && !shaders.are_missing() && shaders.for_rooms().empty(), name + ": and at last all of it is there");
    const size_t late = graphics.late_shaders().size();
    shaders.choose(quality);
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) {
        const int shader = shaders[static_cast<ShaderSet::Kind>(kind)];
        check(shader < 0 || graphics.shader_works(shader), name + ": shader " + std::to_string(kind) + " works");
    }
    check(shaders.pattern(ShaderSet::kNoise) && shaders.pattern(ShaderSet::kLeaves), name + ": the made pictures are there");
    check(graphics.late_shaders().size() == late, name + ": no shader is late");
    printf("%s is there after %d pictures\n", name.c_str(), pictures);
    // Somebody wants to look from behind the player.
    const int own = shaders[ShaderSet::kRelief], page = shaders[ShaderSet::kSoftDown];
    check(!shaders.has(ShaderSet::kAroundPlant), name + ": nobody waits for what only that eye needs");
    shaders.see_around();
    shaders.ask_for_forest(quality, true);
    check(shaders.are_missing(), name + ": until somebody wants it");
    while (shaders.work()) {}
    shaders.go_around(true);
    check(graphics.is_prepared(shaders[is_full(quality) ? ShaderSet::kOpenRelief : ShaderSet::kRelief]), name + ": the eye behind him can see the forest");
    shaders.go_around(false);
    shaders.ask_for(quality);
    check(shaders.are_missing() == (deferred > 0), name + ": even behind him the castle waits until the stairs");
    check(shaders.for_rooms().size() == deferred, name + ": for_rooms names the missing indoor Behind Link shaders too");
    while (shaders.work()) {}
    check(shaders.ready(quality) && shaders[ShaderSet::kRelief] == own && !shaders.has(ShaderSet::kAroundPlant), name + ": and then it is there, and the game's own view has what it had");
    shaders.go_around(true);
    check(shaders[ShaderSet::kRelief] != own && shaders[ShaderSet::kSoftDown] == page && shaders.has(ShaderSet::kAroundPlant) == !is_full(quality), name + ": the other one has its own for the scene alone");
    shaders.go_around(false);
    check(shaders[ShaderSet::kRelief] == own && graphics.late_shaders().size() == late, name + ": and back again without waiting");
}

// The player chooses another one, and takes that back.
void test_other_choice(Graphics& graphics) {
    ShaderSet shaders(graphics);
    shaders.ask_for(Quality::kSmallest);
    while (shaders.work()) {}
    const double before = Stopwatch::now();
    shaders.ask_for(Quality::kLight);
    shaders.work();
    check(shaders.are_missing() && !shaders.ready(Quality::kLight) && shaders.ready(Quality::kSmallest), "the present quality can be drawn until the other is there");
    const double asked_for = shaders.asked_for();  // however long this computer took for the picture between
    check(asked_for >= 0 && asked_for <= Stopwatch::now() - before, "the time counts from the last choice");
    shaders.ask_for(Quality::kLight);
    check(shaders.asked_for() >= asked_for, "and does not begin again when somebody asks for the same");
    shaders.ask_for(Quality::kSmallest);
    check(!shaders.are_missing(), "nothing is missing if nobody wants it any more");
}

// A line in the dark before the title grows with them (Vista::loaded).
void test_share(Graphics& graphics) {
    ShaderSet shaders(graphics);
    shaders.ask_for(Quality::kFull);
    double last = 0;
    int longer = 0;
    while (shaders.work()) {
        const double now = shaders.share();
        check(now >= last && now <= 1, "the share of the shaders that are there goes from " + std::to_string(last) + " to " + std::to_string(now));
        longer += now > last;
        last = now;
    }
    check(shaders.share() == 1 && longer > 5, "it has grown " + std::to_string(longer) + " times until all were there");  // a slow driver has several ready at once
    // Switching to Behind Link indoors must report real progress instead of staying at 1.
    shaders.see_around();
    check(shaders.share() < 1, "Behind Link lowers share indoors before its shaders are prepared");
    double around_last = shaders.share();
    bool saw_incomplete = false;
    while (shaders.work()) {
        const double now = shaders.share();
        check(now >= around_last && now <= 1, "Behind Link share grows monotonically indoors");
        const ShaderSet::Progress current = shaders.progress();
        if (current.all > 0 && current.done < current.all) saw_incomplete = true;
        around_last = now;
    }
    const ShaderSet::Progress after_around = shaders.progress();
    check(saw_incomplete, "progress counts missing Behind Link shaders while preparing");
    check(shaders.share() == 1 && after_around.done == after_around.all && after_around.all > 0, "Behind Link share and progress reach completion");
}

// How long somebody has waited for shaders says how slow the driver is. What goes by while another one needs the time does not, nor what goes by while the
// player is in another app.
void test_pause(Graphics& graphics) {
    constexpr double kWhile = 0.1;  // seconds
    const auto rest = [] {
        for (const double end = Stopwatch::now() + kWhile; Stopwatch::now() < end;) {}
    };
    ShaderSet shaders(graphics);
    shaders.ask_for(Quality::kBest);
    shaders.work();
    rest();
    check(shaders.work() && shaders.waited() >= kWhile, "what goes by between two portions is waiting");
    shaders.pause();
    const double before = shaders.waited();
    rest();
    check(shaders.work() && shaders.waited() == before, "but not after a pause");
}

// On the way from one quality to a better one only what is different has to be translated.
void test_shared(Graphics& graphics) {
    ShaderSet shaders(graphics);
    const auto numbers = [&](Quality quality) {
        shaders.choose(quality);
        std::vector<int> all;
        for (int kind = 0; kind < ShaderSet::kKinds; kind++) all.push_back(shaders[static_cast<ShaderSet::Kind>(kind)]);
        return all;
    };
    const std::vector<int> smallest = numbers(Quality::kSmallest), light = numbers(Quality::kLight), full = numbers(Quality::kFull), best = numbers(Quality::kBest);
    int all = 0, from_smallest = 0, from_light = 0, from_full = 0;
    for (size_t kind = 0; kind < full.size(); kind++) {
        all += full[kind] >= 0;
        from_smallest += full[kind] >= 0 && full[kind] == smallest[kind];
        from_light += full[kind] >= 0 && full[kind] == light[kind];
        from_full += full[kind] >= 0 && full[kind] == best[kind];
    }
    printf("%d shaders in the full quality, %d of them also in the smallest one, %d in the light one, %d in the best one\n", all, from_smallest, from_light, from_full);
    check(2 * from_light > all && 2 * from_full > all, "neighbouring qualities have most shaders in common");

    // Two views draw with them, one after the other in every picture.
    shaders.choose(Quality::kFull);
    const int first = shaders.chosen();
    shaders.choose(Quality::kLight);
    const int second = shaders.chosen();
    shaders.take_up(first);
    check(shaders.quality() == Quality::kFull && shaders[ShaderSet::kRelief] == full[ShaderSet::kRelief], "whoever goes on has his own quality");
    shaders.take_up(second);
    check(shaders.quality() == Quality::kLight && shaders[ShaderSet::kRelief] == light[ShaderSet::kRelief], "and so has the other one");
}

// The same when they only say what everything is, and that the colours for that cannot be taken for each other.
void test_kinds(Graphics& graphics, Quality quality, bool around) {
    ShaderSet shaders(graphics);
    shaders.go_around(around);
    shaders.choose(quality);
    std::vector<int> before;
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) before.push_back(shaders[static_cast<ShaderSet::Kind>(kind)]);
    Kinds kinds(graphics, shaders, Game());
    int exchanged = 0;
    kinds.begin();
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) {
        const int shader = shaders[static_cast<ShaderSet::Kind>(kind)];
        if (shader == before[static_cast<size_t>(kind)]) continue;
        exchanged++;
        test_shader(graphics, shader, "shader " + std::to_string(kind) + " for the kinds of quality " + std::to_string(static_cast<int>(quality) + 1), most_uniforms(quality));
    }
    kinds.end();
    check(exchanged > 12, "the shaders of the scene are exchanged");
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) check(shaders[static_cast<ShaderSet::Kind>(kind)] == before[static_cast<size_t>(kind)], "each is back afterwards");
    for (const PixelKind& one : kPixelKinds) {
        for (const PixelKind& other : kPixelKinds) {
            const int far = std::abs(one.red - other.red) + std::abs(one.green - other.green) + std::abs(one.blue - other.blue);
            check(&one == &other || far > 60, std::string(one.name) + " looks like " + other.name);
        }
    }
}

// In a dark room a body with a colour of this view is as dark as what the game itself has drawn beside it: black where no lamp is, and beside one
// as bright as the game shows that place. So is one that has the colour of a pixel of the game's picture, also if that lies nearer to the lamp or
// further away.
void test_painted(Graphics& graphics, Quality quality) {
    constexpr int kSide = 8, kColour = 200;
    constexpr float kX = 100, kY = 50, kAmbient = 0.75f;
    constexpr float kDull[2] = {0, 1};  // what it is made of does not shine
    const Lighting::Patch patch{kX + 24, kY + 8, 64, 1.6};
    const float light = static_cast<float>(patch.light(kX, kY));
    check(light > 0.2f && light < 0.8f, "the lamp lights the place a little");
    // Where the colour of a body is from: a column of the canvas, and how far to the right of the body that place is in the room.
    struct From {
        float column, aside;
    };
    constexpr From kPainted{2.5f, 0}, kNearer{4.5f, 6}, kFurther{5.5f, -12}, kHere{6.5f, 0};
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    // The canvas has the colour on its left side, and on the right one how the game shows it at these places.
    Pixels canvas;
    canvas.width = canvas.height = kSide;
    for (int at = 0; at < kSide * kSide; at++) {
        const int column = at % kSide;
        const double shown = column < 4 ? 1 : column == 4 ? patch.light(kX + kNearer.aside, kY) : column == 5 ? patch.light(kX + kFurther.aside, kY) : patch.light(kX, kY);
        const uint8_t value = static_cast<uint8_t>(kColour * shown);
        canvas.rgba.insert(canvas.rgba.end(), {value, value, value, 255});
    }
    // The skin of a surface that changes nothing.
    Pixels skin;
    skin.width = skin.height = 1;
    skin.rgba = {132, 130, 132, 128};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide), structure = graphics.add_texture(skin);
    const auto draw = [&](const From& from, float open, bool lamp, float everywhere = 0) {
        std::vector<Corner> corners;
        const bool painted = from.column < 4;
        const float u = painted ? Props::kOnCanvas + from.column : kX + from.aside, v = (painted ? 4.5f : kY) + static_cast<float>(Modeller::kPlain);
        for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) corners.push_back({kX + static_cast<float>(x), kY + static_cast<float>(y), 0, 0x00ff8080, u, v});
        const int mesh = graphics.add_mesh(corners.data(), 1);
        graphics.set_target(target);
        graphics.clear(0);
        graphics.set_view(kX - 1, kY - 1, 2, 2, {0, 0, kSide, kSide});
        graphics.set_shader(shaders[ShaderSet::kBody]);
        put(graphics, "Canvas", {1.0f / kSide, 1.0f / kSide, 1, 1});
        put(graphics, "Flat", {kX + from.aside, kY, from.column, 4.5f});
        put(graphics, "Ambient", {kAmbient, kAmbient, kAmbient});
        put(graphics, "KeyFrom", {0, 0, 1});
        put(graphics, "EyeAt", {kX, kY + 100, 200});
        put(graphics, "Strength", {1, 0, 0.08f + 0.92f * open, 0});
        put(graphics, "Shining", kDull);
        const float bright = static_cast<float>(patch.bright);
        put(graphics, "Patches", {static_cast<float>(patch.x), static_cast<float>(patch.y), lamp ? 1 / static_cast<float>(patch.reach) : 0, 0});
        put(graphics, "Everywhere", {everywhere, everywhere, everywhere});
        put(graphics, "PatchHues", {bright * patch.hue.red, bright * patch.hue.green, bright * patch.hue.blue});
        put_texture(graphics, "Structure", structure, Graphics::kFiltered);
        graphics.draw_mesh(mesh, 0, 1, texture);
        graphics.set_shader(-1);
        graphics.reset_target();
        uint8_t pixel[4];
        graphics.read(target, {kSide / 2, kSide / 2, 1, 1}, pixel);
        graphics.remove_block(mesh);
        return static_cast<int>(pixel[0]);
    };
    const std::string name = "in quality " + std::to_string(static_cast<int>(quality) + 1) + " ";
    const int seen = draw(kHere, 0, true), whole = draw(kPainted, 1, false);
    check(std::abs(whole - static_cast<int>(kColour * kAmbient * 0.8f)) <= 3, name + "one sees all of the colour in a lit room: " + std::to_string(whole));
    check(draw(kPainted, 0, false) == 0, name + "nothing of it is left in a dark one");
    const int some = draw(kPainted, 0, false, 0.25f);
    check(std::abs(some - whole / 4) <= 3 && draw(kPainted, 1, false, 0.25f) == whole, name + "far away from many lamps one still sees some of it: " + std::to_string(some));
    for (const From& from : {kPainted, kNearer, kFurther}) {
        const int beside = draw(from, 0, true);
        check(seen > 10 && std::abs(beside - seen) * 8 <= seen, name + "beside a lamp it is as bright as the game's picture, about: " + std::to_string(beside) + " and " + std::to_string(seen));
    }
    for (const int one : {texture, target, structure}) graphics.remove_texture(one);
}

// A shade takes light from what is below it, from one corner to the next as much as they say, whichever shader draws it: what rises over the walls of a hall
// has its own one in the lighter qualities, and the solid stone around that gets lost in the dark (WallMass::lose_in_the_dark). It is dark whatever colour the thing
// has that it belongs to. Only haze has one of its own (haze_of).
void test_shade(Graphics& graphics, Quality quality) {
    constexpr int kSide = 8, kRed = 200, kOther = 40;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas;
    canvas.width = canvas.height = 1;
    canvas.rgba = {kRed, kOther, kOther, 255};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide);
    const Graphics::Settings before = graphics.settings();
    const struct {
        const char* name;
        ShadePaint paint;
        double keeps;  // so much of its colour one sees
    } kFrom[] = {{"a shade", {}, 0}, {"the shade of a thing in one colour", {0.5f, 0.5f + static_cast<float>(Modeller::kPlain)}, 0}, {"haze", haze_of(PaintBox::kGreenHaze), 0.8}};
    for (const auto& from : kFrom) {
        std::vector<Corner> corners;
        for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
            corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, body_colour(0, 0, y < 0 ? 0 : 255, Matter::kShade), from.paint.u, from.paint.v});
        }
        for (const ShaderSet::Kind kind : {ShaderSet::kBody, ShaderSet::kStorey}) {
            if (!shaders.has(kind)) continue;
            // Storeys take the colour from the paint box when built. Bodies read the red test canvas when drawn.
            const uint8_t wood[] = {0x17, 0x27, 0x1a};  // PaintBox::kGreenHaze
            if (kind == ShaderSet::kStorey) tell_colours(corners, 0, corners.size());
            const int mesh = graphics.add_mesh(corners.data(), 1);
            graphics.set_target(target);
            graphics.clear(0xffffffff);
            graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
            graphics.set_blending(true);
            graphics.set_blend_factors(2, 6, 1, 2);
            graphics.set_shader(shaders[kind]);
            put(graphics, "Canvas", {1, 1, 1, 1});
            put(graphics, "Strength", {1, 0, 1, 0});
            graphics.draw_mesh(mesh, 0, 1, texture);
            graphics.set_shader(-1);
            graphics.reset_target();
            bool is_right = true;
            std::string seen;
            for (int row = 0; row < kSide; row++) {
                uint8_t pixel[4];
                graphics.read(target, {kSide / 2, row, 1, 1}, pixel);
                const double much = (row + 0.5) / kSide;
                for (int i = 0; i < 3; i++) {
                    const int channel = kind == ShaderSet::kStorey ? wood[i] : i ? kOther : kRed;
                    is_right = is_right && std::abs(pixel[i] - static_cast<int>(255 * (1 - much) + channel * from.keeps * much)) <= 3;
                }
                seen += " " + std::to_string(pixel[0]);
            }
            check(is_right, "in quality " + std::to_string(static_cast<int>(quality) + 1) + " " + from.name + (kind == ShaderSet::kStorey ? " over a storey" : " over a body") + " takes as much light as it says:" + seen);
            graphics.remove_block(mesh);
        }
    }
    graphics.set_settings(before);
    for (const int one : {texture, target}) graphics.remove_texture(one);
}

// In the lighter qualities the corners of a storey bring their colour along, and where it has dissolved one sees what is behind it.
void test_storey(Graphics& graphics, Quality quality) {
    constexpr int kSide = 4;
    constexpr float kLight = 0.8f, kShown = 0.8f;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    if (!shaders.has(ShaderSet::kStorey)) return;
    const StoreyColour colour{0.5, 0.25, 0.6};
    std::vector<Corner> corners;
    for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
        corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, 0x00ff8080 | static_cast<uint32_t>(Matter::kStone) << 24, 0, 0});
        colour.tell(corners.back());
    }
    const int mesh = graphics.add_mesh(corners.data(), 1), target = graphics.add_surface(kSide, kSide);
    float shining[2 * Matter::kKinds];
    for (int i = 0; i < 2 * Matter::kKinds; i++) shining[i] = static_cast<float>(i % 2);  // it does not shine
    const Graphics::Settings before = graphics.settings();
    for (const float gone : {0.0f, 0.5f, 1.0f}) {
        graphics.set_target(target);
        graphics.clear(0xffffffff);
        graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
        graphics.set_blending(true);
        graphics.set_blend_factors(2, 6, 1, 2);
        graphics.set_shader(shaders[ShaderSet::kStorey]);
        put(graphics, "EyeAt", {0, 100, 200});
        put(graphics, "Strength", {1, 0, 1, 0});
        put(graphics, "Ambient", {kLight, kLight, kLight});
        put(graphics, "Shining", shining);
        put(graphics, "Gone", gone);
        graphics.draw_mesh(mesh, 0, 1, graphics.plain().texture);
        graphics.set_shader(-1);
        graphics.reset_target();
        uint8_t pixel[4];
        graphics.read(target, {kSide / 2, kSide / 2, 1, 1}, pixel);
        const auto is = [&](int i, double own) { return std::fabs(pixel[i] - 255 * (static_cast<double>(gone) + (1 - static_cast<double>(gone)) * static_cast<double>(kLight * kShown) * own)) <= 2; };
        check(is(0, colour.red) && is(1, colour.green) && is(2, colour.blue),
              "in quality " + std::to_string(static_cast<int>(quality) + 1) + " a storey has the colour that its corners say: " + std::to_string(pixel[0]) + " " + std::to_string(pixel[1]) + " " + std::to_string(pixel[2]));
    }
    // A shade with an edge ends as it does in the better qualities (soft_shade).
    graphics.remove_block(mesh);
    for (Corner& corner : corners) corner = {corner.x, corner.y, 0, body_colour(0, corner.y < 0 ? 0.5 : 1, 255, Matter::kShade), 0, 0};
    const int shade = graphics.add_mesh(corners.data(), 1);
    graphics.set_target(target);
    graphics.clear(0xffffffff);
    graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
    graphics.set_blending(true);
    graphics.set_blend_factors(2, 6, 1, 2);
    graphics.set_shader(shaders[ShaderSet::kStorey]);
    put(graphics, "Gone", 0.0f);
    graphics.draw_mesh(shade, 0, 1, graphics.plain().texture);
    graphics.set_shader(-1);
    graphics.reset_target();
    uint8_t rows[kSide * 4];
    graphics.read(target, {1, 0, 1, kSide}, rows);
    double off = 0;
    for (int row = 0; row < kSide; row++) {
        const double end = std::clamp((0.5 + (row + 0.5) / kSide / 2 - 0.6) / 0.4, 0.0, 1.0), left = end * end * (3 - 2 * end);
        off = std::max(off, std::fabs(rows[row * 4] / 255.0 - left));
    }
    check(off < 0.05, "in quality " + std::to_string(static_cast<int>(quality) + 1) + " a shade in a storey ends as softly as in the better ones: " + std::to_string(off));
    graphics.remove_block(shade);
    graphics.remove_texture(target);
    graphics.set_settings(before);
}

// The watcher flashes with the colours of its picture, both in the dark and by a lamp.
void test_warning(Graphics& graphics, Quality quality) {
    constexpr int kSide = 4;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas;
    canvas.width = canvas.height = 1;
    canvas.rgba = {220, 35, 75, 255};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide);
    std::vector<Corner> corners;
    for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
        corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, body_colour(0, 0, 0, Matter::kFire), 0.5f, 0.5f + static_cast<float>(Modeller::kPlain)});
    }
    const int mesh = graphics.add_mesh(corners.data(), 1);
    for (const float light : {0.0f, 3.0f}) {
        graphics.set_target(target);
        graphics.clear(0);
        graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
        graphics.set_shader(shaders[ShaderSet::kBody]);
        put(graphics, "Canvas", {1, 1, 1, 1});
        put(graphics, "KeyFrom", {0, 0, 1});
        put(graphics, "EyeAt", {0, 100, 200});
        put(graphics, "Strength", {1, 1, 1});
        put(graphics, "Key", {light, light, light});
        put(graphics, "Present", 1.0f);
        put(graphics, "Flares", 0.5f);
        graphics.draw_mesh(mesh, 0, 1, texture);
        graphics.set_shader(-1);
        graphics.reset_target();
        uint8_t pixel[4];
        graphics.read(target, {kSide / 2, kSide / 2, 1, 1}, pixel);
        bool same = pixel[3] == 255;
        for (size_t i = 0; i < 3; i++) same = same && std::abs(pixel[i] - 0.8 * canvas.rgba[i]) <= 2;  // the canvas holds four fifths (shaders.h)
        check(same, "a warning in quality " + std::to_string(static_cast<int>(quality) + 1) + " at light " + std::to_string(light) + " keeps its colours: " +
                        std::to_string(pixel[0]) + "/" + std::to_string(pixel[1]) + "/" + std::to_string(pixel[2]));
    }
    graphics.remove_block(mesh);
    for (const int one : {texture, target}) graphics.remove_texture(one);
}

// Water that runs down a storey is there with every shader that draws one, whether something beats in it or not (StoreyGlow): it shines a little, and the stone under it is darker.
void test_film(Graphics& graphics, Quality quality) {
    constexpr int kSide = 32;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas;
    canvas.width = canvas.height = 1;
    canvas.rgba = {200, 40, 40, 255};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide);
    const ShaderSet::Kind kind = shaders.has(ShaderSet::kStorey) ? ShaderSet::kStorey : ShaderSet::kBody;
    const Graphics::Settings before = graphics.settings();
    // On its way down a wall, so much of it that some of its drops are there at any time, and as the rain behind an opening (CellarWater)
    for (const auto& [ran, reach] : {std::pair{60.0f, 56.0f}, {1034.0f, 12.0f}}) {
        std::vector<Corner> corners;
        for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
            corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, body_colour(0, 1, 255, static_cast<int>(Matter::kWet) | kFlames | kLies), static_cast<float>(131072 + (ran > 1000 ? 12 : 1) * x), ran + reach * static_cast<float>(y)});
        }
        const int mesh = graphics.add_mesh(corners.data(), 1);
        for (const float beat : {0.0f, 1.4f}) {
            graphics.set_target(target);
            graphics.clear(0xff404040);
            graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
            graphics.set_blending(true);
            graphics.set_blend_factors(2, 6, 1, 2);
            graphics.set_shader(shaders[kind]);
            put(graphics, "Canvas", {1, 1, 1, 1});
            put(graphics, "Strength", {1, 0, 1});
            put(graphics, "Beat", {beat, 0, 0, 0});
            put(graphics, "Runs", 1);
            graphics.draw_mesh(mesh, 0, 1, texture);
            graphics.set_shader(-1);
            graphics.reset_target();
            int lighter = 0, darker = 0;
            for (int at = 0; at < kSide * kSide; at++) {
                uint8_t pixel[4];
                graphics.read(target, {at % kSide, at / kSide, 1, 1}, pixel);
                lighter += pixel[2] > 0x40 + 6, darker += pixel[2] < 0x40 - 6;
            }
            // Water on a wall only makes it brighter.
            check(lighter > 10 && (ran <= 1000 || darker > 10), "in quality " + std::to_string(static_cast<int>(quality) + 1) + (ran > 1000 ? " one sees rain behind an opening" : " one sees water on a wall") + (beat > 0 ? " where something may beat" : "") +
                                                   ": " + std::to_string(lighter) + " pixels are lighter, " + std::to_string(darker) + " darker");
        }
        graphics.remove_block(mesh);
    }
    graphics.set_settings(before);
    for (const int one : {texture, target}) graphics.remove_texture(one);
}

// What glows in a storey is only light (gleams.h): it makes brighter what is behind it and covers nothing. For an eye behind the player a pixel is one of a thing or none, but there the
// storeys leave nothing out (Standing::draw_storeys).
void test_own_light(Graphics& graphics, Quality quality) {
    constexpr int kSide = 8, kBehind = 0x40;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas;
    canvas.width = canvas.height = 1;
    canvas.rgba = {200, 40, 40, 255};
    const ShaderSet::Kind kind = shaders.has(ShaderSet::kStorey) ? ShaderSet::kStorey : ShaderSet::kBody;
    std::vector<Corner> corners;
    for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
        corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, body_colour(x, y, 200, static_cast<int>(Matter::kShade) | kGleams), 0, 0});
        if (kind == ShaderSet::kStorey) StoreyColour{0.8, 0.2, 0.2}.tell(corners.back());
    }
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide), mesh = graphics.add_mesh(corners.data(), 1);
    const Graphics::Settings before = graphics.settings();
    for (const bool around : {false, true}) {
        shaders.go_around(around);
        graphics.set_target(target);
        graphics.clear(0xff000000 | kBehind * 0x010101);
        graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
        graphics.set_blending(true);
        graphics.set_blend_factors(2, 6, 1, 2);
        graphics.set_shader(shaders[kind]);
        put(graphics, "Canvas", {1, 1, 1, 1});
        put(graphics, "Strength", {1, 0, 1});
        if (around) put(graphics, "CutAt", 0.0f), put(graphics, "Soft", 0.0f);
        graphics.draw_mesh(mesh, 0, 1, texture);
        graphics.set_shader(-1);
        graphics.reset_target();
        uint8_t pixel[4];
        graphics.read(target, {kSide / 2, kSide / 2, 1, 1}, pixel);
        check(pixel[0] > kBehind + 40 && pixel[1] >= kBehind, "in quality " + std::to_string(static_cast<int>(quality) + 1) + " what glows up there shines" + (around ? " for an eye behind him" : "") + ": " +
                                                                  std::to_string(pixel[0]) + " over " + std::to_string(kBehind));
    }
    shaders.go_around(false);
    graphics.remove_block(mesh);
    graphics.set_settings(before);
    for (const int one : {texture, target}) graphics.remove_texture(one);
}

// The pale edge of a wall is less pale right beside a lamp, and never lighter than it would be without that. In a hollow, where it is darker than the stone, it stays as it is.
void test_beside_lamps(Graphics& graphics) {
    constexpr int kSide = 32;
    constexpr const char* kPlaces = "attribute vec3 in_Position;\nvarying vec2 at;\nvoid main() { at = in_Position.xy * 0.5 + 0.5; gl_Position = vec4(in_Position, 1.0); }\n";
    // Half of what it says in red, and beside that half of the light and half of the gain
    const std::string text = "#define PAINT_BOX " + std::to_string(static_cast<double>(Atlas::kPaints)) + "\nprecision highp float;\nvarying vec2 at;\n" + kFromAbove +
                             "void main() { gl_FragColor = vec4(0.5 * beside_lamps(vec3(2.0 * at.x), 2.0 * at.y), at, 1.0); }\n";
    const int shader = graphics.add_shader("beside lamps", kPlaces, text.c_str()), target = graphics.add_surface(kSide, kSide);
    const Corner corners[] = {{-1, -1, 0, 0xffffffff, 0, 0}, {1, -1, 0, 0xffffffff, 0, 0}, {1, 1, 0, 0xffffffff, 0, 0}, {-1, 1, 0, 0xffffffff, 0, 0}};
    const int mesh = graphics.add_mesh(corners, 1);
    const Graphics::Settings before = graphics.settings();
    graphics.set_target(target);
    graphics.set_blending(false);
    graphics.set_shader(shader);
    graphics.draw_mesh(mesh, 0, 1, graphics.plain().texture);
    graphics.set_shader(-1);
    graphics.reset_target();
    graphics.set_settings(before);
    int hollows = 0, wrong = 0;
    for (int at = 0; at < kSide * kSide; at++) {
        uint8_t pixel[4];
        graphics.read(target, {at % kSide, at / kSide, 1, 1}, pixel);
        const float found = static_cast<float>(pixel[0]) / 127.5f, light = static_cast<float>(pixel[1]) / 127.5f, gain = static_cast<float>(pixel[2]) / 127.5f;
        const float right = gain > 1 ? std::clamp((0.4f * light + 0.5f) / light, 1.0f, gain) / gain : 1;
        hollows += gain < 1;
        wrong += std::fabs(found - right) > 0.04f;
    }
    check(hollows == kSide * kSide / 2 && wrong == 0, "a pale edge is calmer beside a lamp, and dark in a hollow: " + std::to_string(wrong) + " places are not");
    graphics.remove_block(mesh);
    graphics.remove_texture(target);
}

// The more light falls on something, the brighter it is, whatever part of its colours it keeps (Family::own). And red never turns white in it.
void test_strong_light(Graphics& graphics, Quality quality) {
    constexpr int kSide = 4;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas, skin;
    canvas.width = canvas.height = skin.width = skin.height = 1;
    canvas.rgba = {110, 40, 40, 255};
    skin.rgba = {132, 130, 132, 128};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide), structure = graphics.add_texture(skin);
    std::vector<Corner> corners;
    for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
        corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, 0x00ff8080 | static_cast<uint32_t>(Matter::kCloth) << 24, 0.5f, 0.5f + static_cast<float>(Modeller::kPlain)});
    }
    const int mesh = graphics.add_mesh(corners.data(), 1);
    for (const float own : {-1.0f, -0.6f, 0.0f, 0.4f, 1.0f}) {
        float families[4 * Matter::kKinds], shining[2 * Matter::kKinds];
        for (int i = 0; i < 4 * Matter::kKinds; i++) families[i] = i % 4 == 0 ? 0 : i % 4 == 3 ? own : 1;
        for (int i = 0; i < 2 * Matter::kKinds; i++) shining[i] = static_cast<float>(i % 2);  // it does not shine
        int last = 0;
        bool rises = true, is_red = true;
        std::string seen;
        for (const float light : {0.4f, 0.8f, 1.2f, 1.6f, 2.0f, 2.4f, 2.8f, 3.2f, 4.0f, 6.0f}) {
            graphics.set_target(target);
            graphics.clear(0);
            graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
            graphics.set_shader(shaders[ShaderSet::kBody]);
            put(graphics, "Canvas", {1, 1, 1, 1});
            put(graphics, "KeyFrom", {0, 0, 1});
            put(graphics, "EyeAt", {0, 100, 200});
            put(graphics, "Strength", {1, 0, 1, 0});
            put(graphics, "Key", {light, light, light});
            put(graphics, "Pool", {0, 1});  // which is everywhere
            put(graphics, "Families", families);
            put(graphics, "Shining", shining);
            put_texture(graphics, "Structure", structure, Graphics::kFiltered);
            graphics.draw_mesh(mesh, 0, 1, texture);
            graphics.set_shader(-1);
            graphics.reset_target();
            uint8_t pixel[4];
            graphics.read(target, {kSide / 2, kSide / 2, 1, 1}, pixel);
            rises = rises && pixel[0] >= last - 1;
            is_red = is_red && pixel[1] < 0.75 * pixel[0];
            last = pixel[0];
            seen += " " + std::to_string(pixel[0]) + "/" + std::to_string(pixel[1]);
        }
        check(rises && is_red && last > 60, "in quality " + std::to_string(static_cast<int>(quality) + 1) + " much light does not harm what keeps " + std::to_string(own) + " of its colours:" + seen);
    }
    graphics.remove_block(mesh);
    for (const int one : {texture, target, structure}) graphics.remove_texture(one);
}

// Snow lies on the stones of walls under the open sky, and nowhere else. Indoors the same two numbers say where on the canvas the stones of a room
// lie (Roofs::Place). As long as only the second one was asked, the walls of every dungeon were white, and in every season.
void test_snow(Graphics& graphics, Quality quality) {
    constexpr int kSide = 4;
    constexpr float kLeft = WallStones::kMargin, kTop = Atlas::kRoofsTop + WallStones::kMargin;  // of the first room
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas, skin;
    canvas.width = canvas.height = skin.width = skin.height = 1;
    canvas.rgba = {90, 80, 70, 255};
    skin.rgba = {132, 130, 132, 128};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide), structure = graphics.add_texture(skin);
    for (const bool is_top : {false, true}) {
        // It faces up. The canvas has one colour, so it does not matter where its picture is.
        std::vector<Corner> corners;
        for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
            corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, 0xffff8080, WallCourses::kPlain + (is_top ? WallCourses::kRoof : 0), 0});
        }
        const int mesh = graphics.add_mesh(corners.data(), 1);
        const auto draw = [&](float x, float y) {
            graphics.set_target(target);
            graphics.clear(0);
            graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
            graphics.set_shader(shaders[shaders.has(ShaderSet::kReliefWallDry) ? ShaderSet::kReliefWallDry : ShaderSet::kRelief]);
            put(graphics, "Canvas", {1, 1, 1, 1});
            put(graphics, "Ambient", {0.75f, 0.75f, 0.75f});
            put(graphics, "KeyFrom", {0, 0, 1});
            put(graphics, "EyeAt", {0, 100, 200});
            put(graphics, "Strength", {1, 0, 1, 0});
            put(graphics, "Key", {1, 1, 1});
            put(graphics, "Pool", {0, 1});  // which is everywhere
            put(graphics, "ShadeHue", {1, 1, 1});
            put(graphics, "Roof", {x, y});
            put_texture(graphics, "Structure", structure, Graphics::kFiltered);
            graphics.draw_mesh(mesh, 0, 1, texture);
            graphics.set_shader(-1);
            graphics.reset_target();
            std::array<uint8_t, kSide * kSide * 4> seen;
            graphics.read(target, {0, 0, kSide, kSide}, seen.data());
            return seen;
        };
        const std::string name = std::string("in quality ") + std::to_string(static_cast<int>(quality) + 1) + (is_top ? " on top of a wall " : " in a wall ");
        const auto first = draw(kLeft, 0), indoors = draw(kLeft, kTop), summer = draw(Roofs::kUnderTheSky, 0), winter = draw(Roofs::kUnderTheSky, 2);
        check(first[0] > 10 && indoors == first, name + "no snow lies indoors: " + std::to_string(indoors[0]) + " instead of " + std::to_string(first[0]));
        check(winter[0] > summer[0] + 30, name + "it does under the open sky: " + std::to_string(winter[0]) + " and " + std::to_string(summer[0]));
        graphics.remove_block(mesh);
    }
    for (const int one : {texture, target, structure}) graphics.remove_texture(one);
}

// Whoever moves throws a shadow on a thing only from between that and its light, and never on what is over him, like the beam of a gate.
void test_shadow_above(Graphics& graphics, Quality quality) {
    constexpr int kSide = 4, kWide = 16;                // pixels of the target, and of the canvas with the shadows, which shows as many of the floor
    constexpr float kX = 4.5f, kHigh = 20, kFall = 0.4f;  // so its light would go on to the pixel 12.5
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas, skin;
    canvas.width = canvas.height = skin.width = skin.height = 1;
    canvas.rgba = {160, 160, 160, 255};
    skin.rgba = {132, 130, 132, 128};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide), structure = graphics.add_texture(skin);
    std::vector<Corner> corners;
    for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
        corners.push_back({kX + static_cast<float>(x), static_cast<float>(y), kHigh, 0x00ff8080 | static_cast<uint32_t>(Matter::kStone) << 24, 0.5f, 0.5f + static_cast<float>(Modeller::kPlain)});
    }
    const int mesh = graphics.add_mesh(corners.data(), 1);
    // The floor has all of the light, but from there up to 40 pixels above it something is dark.
    Pixels over;
    over.width = over.height = 1;
    over.rgba = {255, 80, 255, 255};
    const int still = graphics.add_texture(over);
    float shining[2 * Matter::kKinds];
    for (int i = 0; i < 2 * Matter::kKinds; i++) shining[i] = static_cast<float>(i % 2);  // it does not shine
    // How bright it is while the floor is dark from one of these pixels to the next, or so much higher over that other floor. A beam is one of a gate.
    const auto draw = [&](int from, int till, float high = 0, bool is_beam = false) {
        Pixels dark;
        dark.width = kWide;
        dark.height = 1;
        for (int column = 0; column < kWide; column++) dark.rgba.insert(dark.rgba.end(), {0, 0, 0, static_cast<uint8_t>(column >= from && column < till ? 255 : 0)});
        const int shadow = graphics.add_texture(dark);
        graphics.set_target(target);
        graphics.clear(0);
        graphics.set_view(kX - 1, -1, 2, 2, {0, 0, kSide, kSide});
        graphics.set_shader(shaders[ShaderSet::kBody]);
        put(graphics, "Canvas", {1, 1, 1, 1});
        put(graphics, "KeyFrom", {0, 0, 1});
        put(graphics, "EyeAt", {kX, 100, 200});
        put(graphics, "Strength", {1, 0, 1, 0});
        put(graphics, "Key", {1, 1, 1});
        put(graphics, "Pool", {0, 1});
        put(graphics, "SunFall", {kFall, 0, 0, 1});
        put(graphics, "Fall", {kFall, 0});
        put(graphics, "OnFloor", {0, 0.5f, 1.0f / kWide, 0});
        put(graphics, "Shining", shining);
        put(graphics, "Stands", {0, 0, high});
        put(graphics, "OnStill", {0.5f, 0.5f, high > 0 ? 1e-6f : 0, 0});
        put(graphics, "Beam", {kX - 2, -2, is_beam ? kX + 2 : 0, is_beam ? 2.0f : 0});
        put_texture(graphics, "Still", still, 0);
        put_texture(graphics, "Shadow", shadow, Graphics::kFiltered);
        put_texture(graphics, "Structure", structure, Graphics::kFiltered);
        graphics.draw_mesh(mesh, 0, 1, texture);
        graphics.set_shader(-1);
        graphics.reset_target();
        uint8_t pixel[4];
        graphics.read(target, {kSide / 2, kSide / 2, 1, 1}, pixel);
        graphics.remove_texture(shadow);
        return static_cast<int>(pixel[0]);
    };
    const std::string name = "in quality " + std::to_string(static_cast<int>(quality) + 1) + " ";
    const int lit = draw(0, 0), kept = draw(0, kWide), above = draw(8, kWide), beside = draw(0, 8);
    check(lit > 60, name + "a thing in the light is bright: " + std::to_string(lit));
    if (quality >= Quality::kFull) check(kept * 10 < lit * 8, name + "who stands between it and the light makes it darker: " + std::to_string(kept) + " and " + std::to_string(lit));
    check(above == lit, name + "who stands below it does not: " + std::to_string(above) + " and " + std::to_string(lit));
    check(quality < Quality::kFull || beside == lit, name + "nor does a shadow that ends below it: " + std::to_string(beside) + " and " + std::to_string(lit));
    const int post = draw(0, 0, 10), beam = draw(0, 0, 10, true), top = draw(0, 0, 24, true);
    check(post == lit && top == lit, name + "what stands on a light floor has light, and the top of a beam: " + std::to_string(post) + " and " + std::to_string(top));
    if (quality >= Quality::kFull) check(beam * 10 < lit * 8, name + "a beam has none in its own shadow, whatever the way below it has: " + std::to_string(beam) + " and " + std::to_string(lit));
    graphics.remove_block(mesh);
    for (const int one : {texture, target, structure, still}) graphics.remove_texture(one);
}

// Low quality splits kReliefPlain into four shorter programs (floor/wall x dry/wet+lava). Each must match the single full Low
// program pixel for pixel across its cases, and the longest must be clearly shorter than the full program.
void test_relief_variants(Graphics& graphics) {
    constexpr int kSide = 4;
    auto make_set = [&](bool full, bool around) {
        if (full) setenv("BEYOND_FULL_RELIEF", "1", 1);
        else unsetenv("BEYOND_FULL_RELIEF");
        ShaderSet shaders(graphics);
        shaders.go_around(around);
        shaders.choose(Quality::kSmallest);
        unsetenv("BEYOND_FULL_RELIEF");
        return shaders;
    };
    Pixels canvas, skin, water_tex, light_tex, shadow_tex;
    canvas.width = canvas.height = skin.width = skin.height = water_tex.width = water_tex.height = light_tex.width = light_tex.height = shadow_tex.width = shadow_tex.height = 1;
    canvas.rgba = {110, 145, 95, 255};
    skin.rgba = {132, 130, 132, 255};
    water_tex.rgba = {180, 140, 200, 150};
    light_tex.rgba = {140, 130, 120, 80};
    shadow_tex.rgba = {60, 120, 40, 80};
    const int tex = graphics.add_texture(canvas), st = graphics.add_texture(skin), wt = graphics.add_texture(water_tex),
              lt = graphics.add_texture(light_tex), sh = graphics.add_texture(shadow_tex), target = graphics.add_surface(kSide, kSide);
    float families[4 * Matter::kKinds] = {};
    for (int i = 0; i < Matter::kKinds; i++) families[4 * i + 0] = 0.7f, families[4 * i + 1] = 1.0f, families[4 * i + 2] = 1.0f, families[4 * i + 3] = 0.2f;
    for (const bool around : {false, true}) {
        const ShaderSet split = make_set(false, around), full = make_set(true, around);
        const size_t full_len = graphics.fragment_text(full[ShaderSet::kRelief]).size();
        const size_t full_words = words_of(graphics.fragment_text(full[ShaderSet::kRelief])).size();
        size_t longest = 0, longest_words = 0;
        for (const ShaderSet::Kind kind : {ShaderSet::kReliefFloorDry, ShaderSet::kRelief, ShaderSet::kReliefWallDry, ShaderSet::kReliefWall}) {
            const int s = split[kind];
            const size_t flen = graphics.fragment_text(s).size(), vlen = graphics.vertex_text(s).size();
            const size_t fwords = words_of(graphics.fragment_text(s)).size(), vwords = words_of(graphics.vertex_text(s)).size();
            if (!around) printf("Low relief variant \"%.*s\": vert %zu B (%zu words), frag %zu B (%zu words)\n",
                                static_cast<int>(graphics.shader_name(s).size()), graphics.shader_name(s).data(), vlen, vwords, flen, fwords);
            longest = std::max(longest, flen);
            longest_words = std::max(longest_words, fwords);
        }
        if (!around) {
            printf("Low relief full: vert %zu B (%zu words), frag %zu B (%zu words); longest variant %zu B (%zu words)\n",
                   graphics.vertex_text(full[ShaderSet::kRelief]).size(), words_of(graphics.vertex_text(full[ShaderSet::kRelief])).size(),
                   full_len, full_words, longest, longest_words);
            check(longest_words < full_words * 80 / 100, "the longest Low relief variant has far fewer active words than the full shader");
        }
        struct Case {
            const char* name;
            ShaderSet::Kind kind;
            bool level, plain, wet, lava, rain;
            float roof_x, roof_y;
        };
        constexpr Case kCases[] = {
            {"floor dry", ShaderSet::kReliefFloorDry, true, false, false, false, false, 16, 16},
            {"floor dry outside", ShaderSet::kReliefFloorDry, true, false, false, false, false, -1, 0},
            {"floor wet", ShaderSet::kRelief, true, false, true, false, false, 16, 16},
            {"floor rain", ShaderSet::kRelief, true, false, false, false, true, -1, 0},
            {"floor lava", ShaderSet::kRelief, true, false, false, true, false, 16, 16},
            {"wall dry", ShaderSet::kReliefWallDry, false, true, false, false, false, 16, 16},
            {"wall dry snow", ShaderSet::kReliefWallDry, false, true, false, false, false, -1, 2},
            {"wall wet", ShaderSet::kReliefWall, false, false, true, false, false, 16, 16},
            {"wall lava", ShaderSet::kReliefWall, false, true, false, true, false, 16, 16},
        };
        for (const Case& c : kCases) {
            std::vector<Corner> corners;
            const float u = c.plain ? WallCourses::kPlain + 1.5f : 1.5f;
            for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
                corners.push_back({static_cast<float>(x), static_cast<float>(y), c.level ? 0.0f : 12.0f, 0xffff8080, u, 1.5f});
            }
            const int mesh = graphics.add_mesh(corners.data(), 1);
            const auto draw = [&](int shader) {
                graphics.set_target(target);
                graphics.clear(0);
                graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
                graphics.set_shader(shader);
                put(graphics, "Canvas", {1, 1, 1, 1});
                put(graphics, "FlatSize", {1, 1});
                put(graphics, "Ambient", {0.4f, 0.45f, 0.5f});
                put(graphics, "Key", {0.8f, 0.8f, 0.7f});
                put(graphics, "KeyFrom", {0, 0, 1});
                put(graphics, "EyeAt", {0, 100, 200});
                put(graphics, "Strength", {1, 0.5f, 1, 0});
                put(graphics, "Pool", {0, 1});
                put(graphics, "ShadeHue", {0.6f, 0.7f, 0.8f});
                put(graphics, "Darker", 0.3f);
                put(graphics, "SunWay", {0, 0, 1});
                put(graphics, "Roof", {c.roof_x, c.roof_y});
                put(graphics, "Level", c.level ? 1.0f : 0.0f);
                put(graphics, "Wet", {c.wet ? 0.6f : 0.0f, 0.2f, 10.0f, 1.0f});
                put(graphics, "Lava", c.lava ? 0.25f : 0.0f);
                put(graphics, "Ways", {0, 0, c.rain ? 1.0f : 0.0f});
                put(graphics, "Night", {0, 0, c.rain ? 1.0f : 0.0f, 10.0f});
                put(graphics, "Soaked", {c.rain ? 0.5f : 0.0f, 0, 0, 0});
                put(graphics, "Deep", {0.1f, 0.2f, 0.4f, 0.3f});
                put(graphics, "Shallow", {0.2f, 0.5f, 0.6f, 0.1f});
                put(graphics, "Web", {0.4f, 0.6f, 0.7f, 0});
                put(graphics, "Stream", {0, 0, 0.5f, 0});
                put(graphics, "Lit", {0.5f, 0.5f, 0.5f, 0.5f});
                put(graphics, "Rough", 0.8f);
                put(graphics, "Families", families);
                put(graphics, "Tones", {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0});
                put_texture(graphics, "Structure", st, Graphics::kFiltered);
                put_texture(graphics, "Water", wt, Graphics::kFiltered);
                put_texture(graphics, "Light", lt, Graphics::kFiltered);
                put_texture(graphics, "Shadow", sh, Graphics::kFiltered);
                put_texture(graphics, "Noise", split.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
                graphics.draw_mesh(mesh, 0, 1, tex);
                graphics.set_shader(-1);
                graphics.reset_target();
                std::array<uint8_t, kSide * kSide * 4> out;
                graphics.read(target, {0, 0, kSide, kSide}, out.data());
                return out;
            };
            const auto a = draw(split[c.kind]), b = draw(full[ShaderSet::kRelief]);
            check(a == b, std::string("Low relief variant matches full program for ") + c.name + (around ? " (around)" : ""));
            graphics.remove_block(mesh);
        }
    }
    for (const int one : {tex, st, wt, lt, sh, target}) graphics.remove_texture(one);
}

// Those of the title's place and of the land around the player alone, which have the same text in every quality or one of two.
void test_place(Drawing& drawing) {
    const ShaderSet shaders(drawing.graphics);
    Heights heights(drawing, shaders, -1);
    heights.shaders(Quality::kFull);
    Horizon(drawing, shaders, -1).add_shaders();
    for (const char* const name : {"far castle", "storm", "storm, small", "bank of clouds", "bank of clouds, small", "trees from the side", "trees around", "land around", "sky around", "sky around, small"}) {
        test_shader(drawing.graphics, drawing.graphics.find_shader(name), name);
    }
}

}  // namespace

int main(int count, char** arguments) {
    const bool is_old = count > 1 && std::strcmp(arguments[count - 1], "old") == 0;
    if (is_old) {
        count--;
        setenv("MESA_GL_VERSION_OVERRIDE", "2.1", 1);
        setenv("MESA_GLSL_VERSION_OVERRIDE", "120", 1);
        setenv("MESA_EXTENSION_OVERRIDE", "-GL_ARB_ES2_compatibility", 1);
    }
    if (!test::open_context(64, 64, is_old)) return 1;
    OpenGL open_gl;
    check(!open_gl.load(test::find) && open_gl.takes_es_shaders != is_old, "it takes the language that is meant");
    printf("OpenGL %s\n", reinterpret_cast<const char*>(open_gl.GetString(gl::kVersion)));
    std::string error;
    {
        Game game;
        Drawing drawing;
        if (count > 1 && !load_game(std::string(arguments[1]) + "/game/pictures.droid", game, error)) return printf("%s\n", error.c_str()), 1;
        if (!(count > 1 ? drawing.start(game, test::find, error) : drawing.graphics.start(test::find, error))) return printf("%s\n", error.c_str()), 1;
        test_beside_lamps(drawing.graphics);
        test_pause(drawing.graphics);
        test_other_choice(drawing.graphics);
        test_share(drawing.graphics);
        test_shared(drawing.graphics);
        for (int quality = 0; quality < kQualities; quality++) test_waiting(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < 2 * kQualities; quality++) test_quality(drawing.graphics, static_cast<Quality>(quality % kQualities), quality >= kQualities);
        for (int quality = 0; quality < 2 * kQualities; quality++) test_kinds(drawing.graphics, static_cast<Quality>(quality % kQualities), quality >= kQualities);
        for (int quality = 0; quality < kQualities; quality++) test_painted(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_shade(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_storey(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_warning(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_film(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_own_light(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_strong_light(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_shadow_above(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_shares(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_taken(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_end_in_light(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_between_windows(drawing.graphics, static_cast<Quality>(quality));
        test_who_stands_by_day();
        test_behind_walls();
        for (int quality = 0; quality < kQualities; quality++) test_snow(drawing.graphics, static_cast<Quality>(quality));
        test_relief_variants(drawing.graphics);
        test_place(drawing);
        if (count > 1) drawing.stop();
        else drawing.graphics.stop();
    }
    test::close_context();
    return result();
}
