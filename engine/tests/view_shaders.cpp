// Whether OpenGL ES 2 takes every shader of the HD-2D view in every quality, also on a graphics processor that can do no more than
// it must. What a refused shader should draw is only missing in the picture, with a line in the log.
//
//   test_view_shaders [REFERENCE] [old]
//
// REFERENCE is the folder that docs/TESTS.md describes. Without it one shader is left out, which holds one of the game's own. `old` does the same
// with a normal OpenGL 2.1 that does not know the language of OpenGL ES, as on macOS (OpenGL::takes_es_shaders). Mesa plays it.
#include <array>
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
#include "view/heights.h"
#include "view/kinds.h"
#include "view/lighting.h"
#include "view/matter.h"
#include "view/props.h"
#include "view/roofs.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/solids.h"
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

void test_quality(Graphics& graphics, Quality quality) {
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    const std::string name = " of quality " + std::to_string(static_cast<int>(quality) + 1);
    std::vector<int> ordinary;
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) {
        const int shader = ordinary.emplace_back(shaders[static_cast<ShaderSet::Kind>(kind)]);
        if (shader < 0) continue;
        test_shader(graphics, shader, "shader " + std::to_string(kind) + name, most_uniforms(quality));
        check(graphics.fragment_text(shader).find("#define HDR") == std::string_view::npos, "shader " + std::to_string(kind) + name + " is made for a display without HDR");
    }
    // Those for a display with HDR. Whatever does not shine is drawn with the same ones.
    shaders.want_bright(true);
    check(shaders.has_other_light() && !shaders.are_bright() && !shaders.ready(quality), "others are needed for HDR" + name);
    shaders.choose(quality);
    check(!shaders.has_other_light() && shaders.are_bright() && shaders.quality() == quality, "and then in use" + name);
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
    shaders.ask_for(quality);
    check(shaders.are_missing(), name + ": then something is missing");
    while (shaders.work()) pictures++;
    check(shaders.ready(quality) && !shaders.are_missing(), name + ": and at last all of it is there");
    const size_t late = graphics.late_shaders().size();
    shaders.choose(quality);
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) {
        const int shader = shaders[static_cast<ShaderSet::Kind>(kind)];
        check(shader < 0 || graphics.shader_works(shader), name + ": shader " + std::to_string(kind) + " works");
    }
    check(shaders.pattern(ShaderSet::kNoise) && shaders.pattern(ShaderSet::kLeaves), name + ": the made pictures are there");
    check(graphics.late_shaders().size() == late, name + ": no shader is late");
    printf("%s is there after %d pictures\n", name.c_str(), pictures);
}

// The player chooses another one, and takes that back.
void test_other_choice(Graphics& graphics) {
    ShaderSet shaders(graphics);
    shaders.ask_for(Quality::kSmallest);
    while (shaders.work()) {}
    shaders.ask_for(Quality::kLight);
    shaders.work();
    check(shaders.are_missing() && !shaders.ready(Quality::kLight) && shaders.ready(Quality::kSmallest), "the present quality can be drawn until the other is there");
    check(shaders.asked_for() < 1, "which was asked for just now");
    shaders.ask_for(Quality::kSmallest);
    check(!shaders.are_missing(), "nothing is missing if nobody wants it any more");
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
}

// The same when they only say what everything is, and that the colours for that cannot be taken for each other.
void test_kinds(Graphics& graphics, Quality quality) {
    ShaderSet shaders(graphics);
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
        put(graphics, "Strength", {1, 0, 0.08f + 0.92f * open});
        put(graphics, "Shining", kDull);
        put(graphics, "Patches", {static_cast<float>(patch.x), static_cast<float>(patch.y), 1 / static_cast<float>(patch.reach), lamp ? static_cast<float>(patch.bright) : 0});
        put(graphics, "Everywhere", {everywhere, everywhere, everywhere});
        put(graphics, "PatchHues", {patch.hue.red, patch.hue.green, patch.hue.blue});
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
// has its own one in the lighter qualities, and the solid stone around that gets lost in the dark (WallMass::lose_in_the_dark).
void test_shade(Graphics& graphics, Quality quality) {
    constexpr int kSide = 8;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas;
    canvas.width = canvas.height = 1;
    canvas.rgba = {200, 40, 40, 255};  // which a shade has nothing of
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide);
    std::vector<Corner> corners;
    for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
        corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, body_colour(0, 0, y < 0 ? 0 : 255, Matter::kShade), 0, 0});
    }
    const int mesh = graphics.add_mesh(corners.data(), 1);
    const Graphics::Settings before = graphics.settings();
    for (const ShaderSet::Kind kind : {ShaderSet::kBody, ShaderSet::kStorey}) {
        if (!shaders.has(kind)) continue;
        graphics.set_target(target);
        graphics.clear(0xffffffff);
        graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
        graphics.set_blending(true);
        graphics.set_blend_factors(2, 6, 1, 2);
        graphics.set_shader(shaders[kind]);
        put(graphics, "Canvas", {1, 1, 1, 1});
        graphics.draw_mesh(mesh, 0, 1, texture);
        graphics.set_shader(-1);
        graphics.reset_target();
        bool is_right = true;
        std::string seen;
        for (int row = 0; row < kSide; row++) {
            uint8_t pixel[4];
            graphics.read(target, {kSide / 2, row, 1, 1}, pixel);
            const int left = static_cast<int>(255 * (1 - (row + 0.5) / kSide));
            for (int i = 0; i < 3; i++) is_right = is_right && std::abs(pixel[i] - left) <= 3;
            seen += " " + std::to_string(pixel[0]);
        }
        check(is_right, "in quality " + std::to_string(static_cast<int>(quality) + 1) + (kind == ShaderSet::kStorey ? " a shade over a storey" : " a shade over a body") + " takes as much light as it says:" + seen);
    }
    graphics.set_settings(before);
    graphics.remove_block(mesh);
    for (const int one : {texture, target}) graphics.remove_texture(one);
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
            put(graphics, "Strength", {1, 0, 1});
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
            graphics.set_shader(shaders[ShaderSet::kRelief]);
            put(graphics, "Canvas", {1, 1, 1, 1});
            put(graphics, "Ambient", {0.75f, 0.75f, 0.75f});
            put(graphics, "KeyFrom", {0, 0, 1});
            put(graphics, "EyeAt", {0, 100, 200});
            put(graphics, "Strength", {1, 0, 1});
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
        put(graphics, "Strength", {1, 0, 1});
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

// Those of the title's place alone, which have the same text in every quality or one of two.
void test_place(Drawing& drawing) {
    const ShaderSet shaders(drawing.graphics);
    Heights heights(drawing, shaders, -1);
    heights.shaders(Quality::kFull);
    for (const char* const name : {"far castle", "storm", "storm, small", "bank of clouds", "bank of clouds, small"}) test_shader(drawing.graphics, drawing.graphics.find_shader(name), name);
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
        test_pause(drawing.graphics);
        test_other_choice(drawing.graphics);
        test_shared(drawing.graphics);
        for (int quality = 0; quality < kQualities; quality++) test_waiting(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_quality(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_kinds(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_painted(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_shade(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_strong_light(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_shadow_above(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_shares(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_taken(drawing.graphics, static_cast<Quality>(quality));
        test_behind_walls();
        for (int quality = 0; quality < kQualities; quality++) test_snow(drawing.graphics, static_cast<Quality>(quality));
        test_place(drawing);
        if (count > 1) drawing.stop();
        else drawing.graphics.stop();
    }
    test::close_context();
    return result();
}
