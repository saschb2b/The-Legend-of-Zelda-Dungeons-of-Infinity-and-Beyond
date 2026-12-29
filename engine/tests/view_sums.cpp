// Whether a shader of floors, walls and bodies counts on something that OpenGL leaves open. For that one chip gives what its author has seen, and the next one bright
// dots or lines:
//   - What all corners of a face have in common gets to its pixels a hair smaller or greater. Whoever takes it there for a whole number is wrong on some of them.
//   - Nobody says what the root of a number below 0 is, where a way without a length leads, or where a place lies between two ends that are the same.
// So everything here is drawn four times: as it is, with all those numbers a hair smaller and greater, and with a mark on every pixel that has such a sum (shader_sums.h).
// And blocks are drawn once more, because nobody shall see which of them can be pushed. All of it holds for the shaders of the view from behind Link as well.
//
//   test_view_sums
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "draw_context.h"
#include "shader_sums.h"
#include "system_checks.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/props.h"
#include "view/roofs.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view/solids.h"
#include "view/thing_shapes.h"
#include "view/wall_courses.h"
#include "view/wall_stones.h"

using namespace beyond;

namespace {

constexpr int kFace = 3, kEach = 4;                        // pixels of a face, and from one to the next
constexpr int kAcross = Matter::kKinds, kDown = 24;        // so many faces
constexpr int kWide = kAcross * kEach, kTall = kDown * kEach;

// The ways they look, across and down: up, to each side, and between those.
constexpr float kWays[][2] = {{0, 0}, {0, 1}, {0, -1}, {1, 0}, {0, 0.707f}, {-0.6f, 0.6f}};
constexpr uint8_t kOpen[] = {255, 254, 117, 0};            // how much light from above gets there
static_assert(std::size(kWays) * std::size(kOpen) == kDown);

// What a face is, by its column.
struct Face {
    float u, v, high;
    uint8_t last;  // the fourth part of its colour
};
using Faces = std::function<Face(int column)>;

// The light of a room.
struct Room {
    const char* name;
    float day, lamp_high;  // 0: without a main light. Below 0: without a lamp
    bool dark = false, wet = false;
};
constexpr Room kRooms[] = {
    {"by day", 1, -1}, {"in the rain", 1, 0, false, true}, {"beside a lamp", 1, 24}, {"with a lamp in the same plane", 1, 0}, {"in a dark room", 0, 12, true}, {"without any light", 0, -1},
};
constexpr size_t kOutside = 2;  // the first of them are those under the sky

struct Textures {
    int canvas, skin, nothing, light, target;
};

void put_matter(Graphics& graphics) {
    float surfaces[8 * Matter::kKinds], shining[2 * Matter::kKinds], families[4 * Matter::kKinds], *to = surfaces, *last = shining, *next = families;
    for (const Surface& surface : kSurfaces) {
        for (const float value : {surface.gloss, surface.sharp, surface.metal, surface.bump}) *to++ = value;
        to = std::copy(std::begin(surface.grain), std::end(surface.grain), to);
        if (surface.small > 0) to[-1] = -surface.small;
        *last++ = surface.gloss * std::min(8 - 8 * surface.sharp, 1.0f) / 4 + std::round(100 * surface.small);
        *last++ = 3 + 110 * surface.sharp * surface.sharp * surface.sharp;
        for (const float value : {0.7f, 1.0f, 1.1f, 0.3f}) *next++ = value;
    }
    put(graphics, "Surfaces", surfaces);
    put(graphics, "Shining", shining);
    put(graphics, "Families", families);
    put(graphics, "Tones", {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.1f, 1, 0});
}

void put_room(Graphics& graphics, const Room& room, const ShaderSet& shaders, const Textures& textures) {
    const float open = room.dark ? 0.0f : 1.0f;
    put(graphics, "Canvas", {0.25f, 0.25f, 1, 1});
    put(graphics, "FlatSize", {3.5f, 3.5f});
    put(graphics, "Ambient", {0.40f * room.day, 0.44f * room.day, 0.5f * room.day});
    put(graphics, "Key", {0.9f * room.day, 0.85f * room.day, 0.7f * room.day});
    put(graphics, "KeyFrom", {-0.35f, 0.45f, 0.82f});
    put(graphics, "KeyShine", {-0.25f, 0.42f, 0.87f});
    put(graphics, "KeyBack", 0.3f);
    put(graphics, "FromGround", {0.1f * room.day, 0.1f * room.day, 0.1f * room.day});
    put(graphics, "EyeAt", {kWide / 2.0f, kTall + 130.0f, 260});
    put(graphics, "Strength", {1, 0.6f, 0.08f + 0.92f * open});
    put(graphics, "Pool", {0, 1});
    put(graphics, "ShadeHue", {0.6f, 0.65f, 0.8f});
    put(graphics, "Fall", {0.3f, 0.3f});
    put(graphics, "Present", 1.0f);
    put(graphics, "Night", {0, 0, room.wet ? 1.0f : 0.0f, 0});
    put(graphics, "Rain", room.wet ? 1.0f : 0.0f);
    put(graphics, "Ways", {0, 0, room.wet ? 1.0f : 0.0f});
    put(graphics, "Wet", {0, 0.17f, 0, open});
    put(graphics, "Growth", {0.5f, 0.7f, 0.3f, 0.6f});
    put(graphics, "OnFloor", {0, 0, 1.0f / kWide, 1.0f / kTall});
    if (shaders.is_around()) {
        put(graphics, "Sides", 1.0f);
        put(graphics, "Vault", {0, 0, 0, room.dark || room.day == 0 ? 1.0f : 0.0f});
    }
    // The lamp hangs right over the middle of a pixel, or lies in it.
    float places[4 * 8] = {}, colours[4 * 8] = {}, patches[4 * 12] = {}, hues[3 * 12] = {};
    const float x = kEach * 15 + 1.5f, y = kEach * 9 + 1.5f;
    if (room.lamp_high >= 0) {
        for (const auto& [at, value] : {std::pair{0, x}, {1, y}, {2, room.lamp_high}, {3, 0.01f}}) places[at] = value;
        for (const auto& [at, value] : {std::pair{0, 2.6f}, {1, 1.6f}, {2, 0.7f}, {3, 2.0f}}) colours[at] = value;
    }
    if (room.dark) {
        patches[0] = x, patches[1] = y, patches[2] = 0.01f;
        hues[0] = hues[1] = hues[2] = 2.2f;
        put(graphics, "Everywhere", {0.04f, 0.04f, 0.04f});
        put(graphics, "FromFires", {0.35f, 0, 1});
    }
    put(graphics, "LampAt", places);
    put(graphics, "LampColour", colours);
    put(graphics, "Patches", patches);
    put(graphics, "PatchHues", hues);
    put_matter(graphics);
    put_texture(graphics, "Structure", textures.skin, Graphics::kFiltered);
    put_texture(graphics, "Light", textures.light, Graphics::kFiltered);
    for (const char* const name : {"Shadow", "Still", "Kept", "Thrown", "Returned", "Mirror", "Water", "Prints"}) put_texture(graphics, name, textures.nothing, Graphics::kFiltered);
    constexpr const char* kPatterns[] = {"Noise", "Grain", "Leaves", "Bark"};
    for (int i = 0; i < ShaderSet::kPatterns; i++) {
        if (const int pattern = shaders.pattern(static_cast<ShaderSet::Pattern>(i))) put_texture(graphics, kPatterns[i], pattern, Graphics::kFiltered | Graphics::kRepeated);
    }
}

// A shader and its three changed copies.
struct Copies {
    int as_it_is, less, more, marked;
};
Copies copies_of(Graphics& graphics, int shader, std::vector<std::string>& texts) {
    // Graphics only keeps views of them
    const auto add = [&](std::string vertex, std::string fragment) {
        texts.push_back(std::move(vertex));
        texts.push_back(std::move(fragment));
        return graphics.add_shader("copy", texts[texts.size() - 2], texts.back());
    };
    const std::string corners(graphics.vertex_text(shader)), pixels(graphics.fragment_text(shader));
    return {shader, add(corners, test::off_by_a_hair(pixels, "0.999998")), add(corners, test::off_by_a_hair(pixels, "1.000002")),
            add(test::counting_open_sums(corners, false), test::counting_open_sums(pixels, true))};
}

using Values = std::vector<std::pair<const char*, std::array<float, 4>>>;  // what is different in this scene

struct Scene {
    std::string name;
    ShaderSet::Kind kind;
    Values values;
    Faces faces;
    size_t rooms = std::size(kRooms);  // so many of them
};

std::vector<Corner> corners_of(const Faces& faces) {
    std::vector<Corner> corners;
    for (int row = 0; row < kDown; row++) {
        const auto& way = kWays[static_cast<size_t>(row) % std::size(kWays)];
        const uint8_t open = kOpen[static_cast<size_t>(row) / std::size(kWays)];
        for (int column = 0; column < kAcross; column++) {
            const Face face = faces(column);
            const auto part = [](float value) { return static_cast<uint32_t>(128 + 127 * value + 0.5f); };
            const uint32_t colour = part(way[0]) | part(way[1]) << 8 | static_cast<uint32_t>(open) << 16 | static_cast<uint32_t>(face.last) << 24;
            for (const auto& [x, y] : {std::pair{0, 0}, {1, 0}, {1, 1}, {0, 1}}) {
                corners.push_back({static_cast<float>(column * kEach + x * kFace), static_cast<float>(row * kEach + y * kFace), face.high, colour, face.u, face.v});
            }
        }
    }
    return corners;
}

using Seen = std::vector<uint8_t>;

// The part of the room that is seen
struct Part {
    float left = 0, top = 0, wide = kWide, tall = kTall;
};

Seen draw(Graphics& graphics, const ShaderSet& shaders, int shader, const std::vector<Corner>& corners, const Values& values, const Room& room, const Textures& textures, const Part& part = {}) {
    const auto faces = static_cast<uint32_t>(corners.size() / 4);
    const int mesh = graphics.add_mesh(corners.data(), faces);
    graphics.set_target(textures.target);
    graphics.clear(0);
    graphics.set_view(part.left, part.top, part.wide, part.tall, {0, 0, kWide, kTall});
    graphics.set_shader(shader);
    put_room(graphics, room, shaders, textures);
    for (const auto& [name, value] : values) put(graphics, name, {value[0], value[1], value[2], value[3]});
    graphics.draw_mesh(mesh, 0, faces, textures.canvas);
    graphics.set_shader(-1);
    graphics.reset_target();
    Seen seen(static_cast<size_t>(kWide * kTall * 4));
    graphics.read(textures.target, {0, 0, kWide, kTall}, seen.data());
    graphics.remove_block(mesh);
    return seen;
}

std::string where(const ShaderSet& shaders, const Room& room) {
    return "in quality " + std::to_string(static_cast<int>(shaders.quality()) + 1) + (shaders.is_around() ? " behind Link " : " ") + room.name + ", ";
}

int how_far(const uint8_t* one, const uint8_t* other) {
    int far = 0;
    for (int i = 0; i < 3; i++) far = std::max(far, std::abs(one[i] - other[i]));
    return far;
}

void test_scene(Graphics& graphics, const ShaderSet& shaders, const Copies& copies, const Scene& scene, const Room& room, const Textures& textures) {
    const std::vector<Corner> corners = corners_of(scene.faces);
    const auto seen_by = [&](int shader) { return draw(graphics, shaders, shader, corners, scene.values, room, textures); };
    // The faces for which more than half of the pixels say yes
    const auto find = [&](const std::vector<uint8_t>& seen, int most, auto&& is_wrong) {
        std::string found;
        int all = 0;
        for (int at = 0; at < kAcross * kDown; at++) {
            const int column = at % kAcross, row = at / kAcross;
            int wrong = 0;
            for (int pixel = 0; pixel < kFace * kFace; pixel++) {
                wrong += is_wrong(&seen[static_cast<size_t>(((row * kEach + pixel / kFace) * kWide + column * kEach + pixel % kFace) * 4)], static_cast<size_t>(((row * kEach + pixel / kFace) * kWide + column * kEach + pixel % kFace) * 4));
            }
            if (wrong <= most) continue;
            if (all++ < 3) found += " (matter or stone " + std::to_string(column) + ", way " + std::to_string(row % static_cast<int>(std::size(kWays))) + ", light " + std::to_string(kOpen[static_cast<size_t>(row) / std::size(kWays)]) + ")";
        }
        return all ? std::to_string(all) + " faces:" + found : std::string();
    };
    const std::string name = where(shaders, room) + scene.name;
    const Seen first = seen_by(copies.as_it_is);
    check(room.day == 0 || std::any_of(first.begin(), first.end(), [](uint8_t part) { return part > 40 && part < 250; }), name + ": something is seen");
    for (const auto& [shader, how] : {std::pair{copies.less, "smaller"}, {copies.more, "greater"}}) {
        const std::string other = find(seen_by(shader), kFace * kFace / 2, [&](const uint8_t* pixel, size_t at) { return how_far(pixel, &first[at]) > 6; });
        check(other.empty(), name + ": what the corners send is a hair " + how + ", and that changes " + other);
    }
    const std::string open = find(seen_by(copies.marked), 0, [](const uint8_t* pixel, size_t) { return pixel[0] > 200 && pixel[1] < 3 && pixel[2] > 200; });
    check(open.empty(), name + ": a sum has no result that OpenGL promises, for " + open);
}

// Most blocks are scenery, on a grid of 8 pixels. One that can be pushed is a thing, whose corners begin at 0.
std::vector<Corner> block_at(double x, double y) {
    ShapeFaces shape;
    SolidPlace place;
    place.x = x, place.y = y, place.rows = 16;
    add_shape(ThingShape::kBlock, place, kFineShapes, shape);
    for (size_t at = 0; at + 4 <= shape.seen.size(); at += 4) std::swap(shape.seen[at + 2], shape.seen[at + 3]);  // around the face
    return std::move(shape.seen);
}

void test_blocks(Graphics& graphics, const ShaderSet& shaders, const Room& room, const Textures& textures) {
    const std::string name = where(shaders, room);
    const auto seen_at = [&](const std::vector<Corner>& corners, float left, float top, const Part& part) {
        return draw(graphics, shaders, shaders[ShaderSet::kBody], corners, {{"Stands", {left, top, 0, 0}}}, room, textures, part);
    };
    const auto farthest = [](const Seen& one, const Seen& other) {
        int far = 0;
        for (size_t at = 0; at < one.size(); at += 4) far = std::max(far, how_far(&one[at], &other[at]));
        return far;
    };
    const std::vector<Corner> loose = block_at(0, 0);
    constexpr int kUnseen = 4;  // so far apart both may be, because wet stone makes much of a hair in a slope. With marks at another place it is 15 and more
    // Beside the lamp, five times as large as in the game
    const auto around = [](float left, float foot) { return Part{left - 4, foot - 16, kWide / 5.0f, kTall / 5.0f}; };
    Seen first;
    for (const auto& [left, foot] : {std::pair{64.0f, 32.0f}, {72.0f, 32.0f}, {64.0f, 40.0f}, {72.0f, 40.0f}}) {
        const Seen fixed = seen_at(block_at(static_cast<double>(left), static_cast<double>(foot)), 0, 0, around(left, foot));
        const int other = farthest(fixed, seen_at(loose, left, foot, around(left, foot)));
        check(other <= kUnseen, name + "nobody sees which block can be pushed, but by " + std::to_string(other) + " at " + std::to_string(static_cast<int>(left)) + ", " + std::to_string(static_cast<int>(foot)));
        if (first.empty()) first = fixed;
    }
    // A lamp would shine on it from another side then.
    if (room.lamp_high >= 0) return;
    const int slid = farthest(first, seen_at(loose, 67, 32, around(67, 32)));
    check(slid <= kUnseen, name + "the marks of a block go with it when somebody pushes it: " + std::to_string(slid));
}

// Scenery and things of every matter, in one colour each, on the canvas and from the picture, and those that are special (Modeller::kSpecial).
std::vector<Scene> scenes_of_bodies() {
    std::vector<Scene> scenes;
    for (const bool special : {false, true}) {
        for (const auto& [name, u, v] : {std::tuple{"in one colour of the picture", 1.5f, 1.5f + static_cast<float>(Modeller::kPlain)},
                                         {"in one colour of our own", 2.5f + static_cast<float>(Props::kOnCanvas), 1.5f + static_cast<float>(Modeller::kPlain)}, {"with a picture", 1.3f, 1.7f}}) {
            const auto faces = [u = u, v = v, special](int column) { return Face{u, v, 0, static_cast<uint8_t>(column | (special ? 128 : 0))}; };
            const std::string what = std::string(name) + (special ? ", special ones" : "");
            scenes.push_back({"scenery " + what, ShaderSet::kBody, {}, faces});
            scenes.push_back({"things " + what, ShaderSet::kBody, {{"Stands", {0.01f, 0, 0, 0}}, {"Own", {1.1f, 0, 0, 0}}}, faces});
        }
    }
    return scenes;
}

// The ground and every kind of stone of a wall: its sides, its top, the pale edge of that and the ledges, indoors, under the sky and in the snow.
std::vector<Scene> scenes_of_walls(ShaderSet::Kind floor_kind, ShaderSet::Kind wall_kind) {
    std::vector<Scene> scenes;
    const auto of_matter = [](bool top) {
        return [top](int column) { return Face{1.5f + (top ? WallCourses::kRoof : 0), 1.5f + 8192 * static_cast<float>(column), 0, 255}; };
    };
    const auto of_stone = [](float add, float high) {
        return [add, high](int column) {
            // Each of the eight colours of a wall's stone in full light, as its pale edge, in half and in hardly any light
            constexpr uint8_t kStones[] = {255, static_cast<uint8_t>(WallCourses::kOnEdge * 255 + 0.5), 160, 20};
            return Face{WallCourses::kPlain + add + 0.5f + static_cast<float>(column % 8), 1.25f, high, kStones[column / 8]};
        };
    };
    const float inside = WallStones::kMargin;
    for (const auto& [name, x, y] : {std::tuple{"", inside, inside}, {" under the sky", static_cast<float>(Roofs::kUnderTheSky), 0.0f}, {" in the snow", static_cast<float>(Roofs::kUnderTheSky), 2.0f}}) {
        const std::array<float, 4> roof = {x, y, 0, 0};
        const size_t rooms = x < 0 ? kOutside : std::size(kRooms);
        if (floor_kind != ShaderSet::kKinds) scenes.push_back({std::string("the ground") + name, floor_kind, {{"Roof", roof}, {"Level", {1, 0, 0, 0}}}, of_matter(false), rooms});
        if (wall_kind == ShaderSet::kKinds) continue;
        scenes.push_back({std::string("what stands") + name, wall_kind, {{"Roof", roof}}, of_matter(false), rooms});
        scenes.push_back({std::string("tops with a picture") + name, wall_kind, {{"Roof", roof}}, of_matter(true), rooms});
        for (const auto& [stone, rough, crag] : {std::tuple{"cut", 0.0f, 0.0f}, {"rough", 1.0f, 0.0f}, {"grown", 0.6f, 1.5f}}) {
            const Values values = {{"Roof", roof}, {"Rough", {rough, 0, 0, 0}}, {"Crag", {crag, 0, 0, 0}}};
            scenes.push_back({std::string(stone) + " stones" + name, wall_kind, values, of_stone(0, 12), rooms});
            scenes.push_back({std::string("tops of ") + stone + " walls" + name, wall_kind, values, of_stone(WallCourses::kRoof, 34), rooms});
        }
    }
    return scenes;
}

void test_quality(Graphics& graphics, Quality quality, bool around, const Textures& textures) {
    ShaderSet shaders(graphics);
    shaders.go_around(around);
    shaders.choose(quality);
    std::vector<std::string> texts;
    texts.reserve(24);
    std::vector<std::pair<ShaderSet::Kind, std::vector<Scene>>> groups = {{ShaderSet::kBody, scenes_of_bodies()}};
    if (quality == Quality::kSmallest) {
        groups.push_back({ShaderSet::kRelief, scenes_of_walls(ShaderSet::kRelief, ShaderSet::kKinds)});
        groups.push_back({ShaderSet::kReliefFloorDry, scenes_of_walls(ShaderSet::kReliefFloorDry, ShaderSet::kKinds)});
        groups.push_back({ShaderSet::kReliefWall, scenes_of_walls(ShaderSet::kKinds, ShaderSet::kReliefWall)});
        groups.push_back({ShaderSet::kReliefWallDry, scenes_of_walls(ShaderSet::kKinds, ShaderSet::kReliefWallDry)});
    } else {
        groups.push_back({ShaderSet::kRelief, scenes_of_walls(ShaderSet::kRelief, ShaderSet::kRelief)});
    }
    for (const auto& [kind, scenes] : groups) {
        const Copies copies = copies_of(graphics, shaders[kind], texts);
        for (const int shader : {copies.less, copies.more, copies.marked}) check(graphics.shader_works(shader), "the changed copies are good shaders");
        for (const Scene& scene : scenes) {
            for (size_t room = 0; room < scene.rooms; room++) test_scene(graphics, shaders, copies, scene, kRooms[room], textures);
        }
    }
    for (const Room& room : kRooms) test_blocks(graphics, shaders, room, textures);
}

}  // namespace

int main() {
    if (!test::open_context(64, 64)) return 1;
    {
        Graphics graphics;
        std::string error;
        if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
        const auto one = [&](std::initializer_list<uint8_t> colour) {
            Pixels pixels;
            pixels.width = pixels.height = 1;
            pixels.rgba = colour;
            return graphics.add_texture(pixels);
        };
        Pixels canvas;
        canvas.width = canvas.height = 4;
        for (int i = 0; i < 16; i++) canvas.rgba.insert(canvas.rgba.end(), {static_cast<uint8_t>(90 + 6 * i), static_cast<uint8_t>(150 - 5 * i), 80, 255});
        const Textures textures{graphics.add_texture(canvas), one({132, 130, 132, 128}), one({0, 0, 0, 0}), one({96, 84, 70, 60}), graphics.add_surface(kWide, kTall)};
        for (int quality = 0; quality < kQualities; quality++) {
            for (const bool around : {false, true}) test_quality(graphics, static_cast<Quality>(quality), around, textures);
        }
        graphics.stop();
    }
    test::close_context();
    return result();
}
