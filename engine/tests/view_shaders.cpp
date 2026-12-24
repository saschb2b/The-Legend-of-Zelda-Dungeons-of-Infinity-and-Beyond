// Whether OpenGL ES 2 takes every shader of the HD-2D view in every quality, also on a graphics processor that can do no more than
// it must. What a refused shader should draw is only missing in the picture, with a line in the log.
//
//   test_view_shaders [REFERENCE]
//
// REFERENCE is the folder that docs/TESTS.md describes. Without it one shader is left out, which holds one of the game's own.
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "data/game.h"
#include "draw/drawing.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/backdrop.h"
#include "view/kinds.h"
#include "view/lighting.h"
#include "view/matter.h"
#include "view/props.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/sky_shaders.h"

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

void test_shader(Graphics& graphics, int shader, const std::string& name) {
    check(graphics.shader_works(shader), name + " is refused");
    const std::vector<std::string> corners = words_of(graphics.vertex_text(shader)), pixels = words_of(graphics.fragment_text(shader));
    // No OpenGL ES 2 may have less than these, and some have no more.
    const int varyings = count_varyings(corners), textures = count_textures(pixels);
    check(varyings <= 8, name + " has " + std::to_string(varyings) + " varyings");
    check(textures <= 8, name + " reads " + std::to_string(textures) + " textures");
}

void test_quality(Graphics& graphics, Quality quality) {
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    for (int kind = 0; kind < ShaderSet::kKinds; kind++) {
        const int shader = shaders[static_cast<ShaderSet::Kind>(kind)];
        if (shader >= 0) test_shader(graphics, shader, "shader " + std::to_string(kind) + " of quality " + std::to_string(static_cast<int>(quality) + 1));
    }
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
        test_shader(graphics, shader, "shader " + std::to_string(kind) + " for the kinds of quality " + std::to_string(static_cast<int>(quality) + 1));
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
// as bright as the game shows that place.
void test_painted(Graphics& graphics, Quality quality) {
    constexpr int kSide = 8, kColour = 200;
    constexpr float kX = 100, kY = 50, kAmbient = 0.75f;
    const Lighting::Patch patch{kX + 24, kY + 8, 64, 1.6};
    const float light = static_cast<float>(patch.light(kX, kY));
    check(light > 0.2f && light < 0.8f, "the lamp lights the place a little");
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    // The canvas has the colour on its left side, and on the right one how the game shows it there.
    Pixels canvas;
    canvas.width = canvas.height = kSide;
    for (int at = 0; at < kSide * kSide; at++) {
        const uint8_t value = static_cast<uint8_t>(static_cast<float>(kColour) * (at % kSide < kSide / 2 ? 1 : light));
        canvas.rgba.insert(canvas.rgba.end(), {value, value, value, 255});
    }
    // The skin of a surface that changes nothing.
    Pixels skin;
    skin.width = skin.height = 1;
    skin.rgba = {132, 130, 132, 128};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide), structure = graphics.add_texture(skin);
    const auto draw = [&](bool painted, float open, bool lamp) {
        std::vector<Corner> corners;
        const float u = painted ? Props::kOnCanvas + 2 : 6, v = 4 + static_cast<float>(Modeller::kPlain);
        for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) corners.push_back({kX + static_cast<float>(x), kY + static_cast<float>(y), 0, 0x00ff8080, u, v});
        const int mesh = graphics.add_mesh(corners.data(), 1);
        graphics.set_target(target);
        graphics.clear(0);
        graphics.set_view(kX - 1, kY - 1, 2, 2, {0, 0, kSide, kSide});
        graphics.set_shader(shaders[ShaderSet::kBody]);
        put(graphics, "Canvas", {1.0f / kSide, 1.0f / kSide, 1, 1});
        put(graphics, "Ambient", {kAmbient, kAmbient, kAmbient});
        put(graphics, "KeyFrom", {0, 0, 1});
        put(graphics, "EyeAt", {kX, kY + 100, 200});
        put(graphics, "Strength", {1, 0, 0.08f + 0.92f * open});
        put(graphics, "Patches", {static_cast<float>(patch.x), static_cast<float>(patch.y), 1 / static_cast<float>(patch.reach), lamp ? static_cast<float>(patch.bright) : 0});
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
    const int seen = draw(false, 0, true), whole = draw(true, 1, false);
    check(std::abs(whole - static_cast<int>(kColour * kAmbient * 0.8f)) <= 3, name + "one sees all of the colour in a lit room: " + std::to_string(whole));
    check(draw(true, 0, false) == 0, name + "nothing of it is left in a dark one");
    const int beside = draw(true, 0, true);
    check(seen > 10 && std::abs(beside - seen) * 8 <= seen, name + "beside a lamp it is as bright as the game's picture, about: " + std::to_string(beside) + " and " + std::to_string(seen));
    for (const int one : {texture, target, structure}) graphics.remove_texture(one);
}

// Those of the title's place alone, which have the same text in every quality or one of two.
void test_place(Drawing& drawing) {
    const ShaderSet shaders(drawing.graphics);
    Backdrop backdrop(drawing, shaders);
    backdrop.open(Quality::kFull, -1, 1);
    for (const char* const name : {"night", "night, small", "far mist", "far mist, small", "distant", "breaking clouds"}) test_shader(drawing.graphics, drawing.graphics.find_shader(name), name);
    test_shader(drawing.graphics, drawing.graphics.add_shader("gleam", std::string(kPrecision) + kGleamVertex, std::string(kPrecision) + kGleamFragment), "gleam");
}

}  // namespace

int main(int count, char** arguments) {
    if (!test::open_context(64, 64)) return 1;
    std::string error;
    {
        Game game;
        Drawing drawing;
        if (count > 1 && !load_game(std::string(arguments[1]) + "/game/pictures.droid", game, error)) return printf("%s\n", error.c_str()), 1;
        if (!(count > 1 ? drawing.start(game, test::find, error) : drawing.graphics.start(test::find, error))) return printf("%s\n", error.c_str()), 1;
        for (int quality = 0; quality < kQualities; quality++) test_quality(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_kinds(drawing.graphics, static_cast<Quality>(quality));
        for (int quality = 0; quality < kQualities; quality++) test_painted(drawing.graphics, static_cast<Quality>(quality));
        test_place(drawing);
        if (count > 1) drawing.stop();
        else drawing.graphics.stop();
    }
    test::close_context();
    return result();
}
