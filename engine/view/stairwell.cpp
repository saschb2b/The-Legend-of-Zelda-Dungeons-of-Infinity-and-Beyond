#include "view/stairwell.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/look.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kWall = 112, kHole = 54, kWalks = 86;  // how far the wall, the edge of the steps and the hero are from the middle
constexpr float kRise = 6, kThick = 11;                // how high a step is, and how thick the stair
constexpr int kStepsAround = 36;
constexpr float kTurn = 6.2831853f / static_cast<float>(kStepsAround);
constexpr int kFirst = -11, kLast = 128;               // the step that he comes from, and the last one that can be seen
constexpr float kComes = -2.6f;                        // the step on which one first sees him

// A place on the stair, counted in steps from the north on. They lead down to the left here, the shader turns that around.
Place on_stair(float step, float radius, float z) { return {-radius * std::sin(step * kTurn), -radius * std::cos(step * kTurn), z}; }
float height_of(int step) { return -kRise * static_cast<float>(step); }

// Which way a surface faces, and what it is.
enum What { kIsWall, kIsTop, kIsFront, kIsSide };
uint32_t facing(float x, float y, float z, What what) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(value * 127 + 128)); };
    return part(x) | part(y) << 8 | part(z) << 16 | static_cast<uint32_t>(what) << 24;
}

// The hue of the walls on each floor of the game, by its number. White is stone without one.
constexpr Colour kStoneOfFloor[] = {
    {1.00f, 1.00f, 1.00f}, {1.14f, 1.01f, 0.52f}, {1.00f, 0.92f, 1.40f}, {0.97f, 0.98f, 1.14f}, {1.00f, 1.00f, 1.00f},
    {1.00f, 0.90f, 1.46f}, {1.10f, 0.99f, 0.74f}, {1.18f, 0.84f, 1.06f}, {0.76f, 1.16f, 0.78f}, {0.76f, 0.92f, 1.72f},
    {1.20f, 0.95f, 0.72f}, {1.00f, 0.99f, 1.02f}, {1.01f, 0.99f, 1.00f}, {0.98f, 0.97f, 1.10f},
};
const Colour& stone_of(int floor) { return kStoneOfFloor[std::clamp(floor, 0, static_cast<int>(std::size(kStoneOfFloor)) - 1)]; }

// A light with only so much of its colour that the stones still show theirs.
Colour paler(const Colour& light) { return light * 0.4f + Colour{1, 1, 1} * (0.6f * std::max({light.red, light.green, light.blue})); }
Colour brightest(const Colour& colour, float most) { return colour * (most / std::max({colour.red, colour.green, colour.blue, 0.01f})); }

// First one sees him and then the stones around him, and his own light is also the last that goes out.
float light_on_him(float light) { return softly(part_of(light, 0, 0.6f)); }
float light_around(float light) { return softly(part_of(light, 0.28f, 1)); }

}  // namespace

Place Stairwell::place_of(float walked, float side) {
    const float step = kComes + walked / (kWalks * kTurn), whole = std::floor(step), part = step - whole;
    // He stays on a step until his foot goes down to the next one.
    Place place = on_stair(step, kWalks, -kRise * (whole + softly(part_of(part, 0.45f, 1.0f))));
    place.x *= -side;
    return place;
}

// He turns to the side in the door, and then one sees him on the stair. He goes down into the dark there.
Stairwell::Passage Stairwell::leaving(float picture, float seen) {
    constexpr float kDims = 4, kGoesOut = 16.2f, kLights = 6;  // pictures, and sixtieths of a second in which the stair gets light
    const float next = std::max(part_of(seen, 0, kSeen), part_of(picture, kBegins, kEnds));  // whoever is in a hurry comes there as well
    return {softly(part_of(picture, kDims, kBegins)), part_of(seen, 0, kLights) * (1 - part_of(picture, kGoesOut, kEnds)), next};
}

// Then the light of the next floor finds him, and its room opens around the door through which he comes.
Stairwell::Passage Stairwell::arriving(float since) {
    constexpr float kFinds = 9, kOpen = 52;
    return {1 - softly(part_of(since, kFinds, kOpen)), 0, 1};
}

void Stairwell::close() {
    if (mesh_) graphics_.remove_block(mesh_);
    mesh_ = 0;
}

// From the back to the front: the wall, and then the steps from the lowest up, since nothing lies over what is higher.
void Stairwell::build() {
    std::vector<Corner> corners;
    const auto add = [&](const Place& place, uint32_t how, float u, float v) { corners.push_back({place.x, place.y, place.z, how, u, v}); };
    constexpr float kTop = 150;
    const float bottom = height_of(kLast);
    for (int i = kFirst; i < -kFirst; i++) {
        const float from = static_cast<float>(i), to = from + 1;
        const auto inwards = [&](float step) { return facing(std::sin(step * kTurn), std::cos(step * kTurn), 0, kIsWall); };
        add(on_stair(from, kWall, kTop), inwards(from), from, kTop);
        add(on_stair(to, kWall, kTop), inwards(to), to, kTop);
        add(on_stair(to, kWall, bottom), inwards(to), to, bottom);
        add(on_stair(from, kWall, bottom), inwards(from), from, bottom);
    }
    // Like the walls of a room it is cut open towards the camera.
    const auto cut = [&] {
        const float top = height_of(kFirst), first = static_cast<float>(kFirst), low = top - kRise - kThick;
        const uint32_t front = facing(std::cos(first * kTurn), -std::sin(first * kTurn), 0, kIsFront);
        add(on_stair(first, kHole, top), front, 0, 0);
        add(on_stair(first, kWall, top), front, kWall - kHole, 0);
        add(on_stair(first, kWall, low), front, kWall - kHole, kRise * 1.5f);
        add(on_stair(first, kHole, low), front, 0, kRise * 1.5f);
    };
    for (int step = kLast - 1; step >= kFirst; step--) {
        const float top = height_of(step), from = static_cast<float>(step), to = from + 1;
        // Its side, down to a slope that goes on from step to step. It faces the middle of the well.
        constexpr int kParts = 2;
        for (int i = 0; i < kParts; i++) {
            const float a = from + static_cast<float>(i) / kParts, b = a + 1.0f / kParts;
            const auto edge = [&](float at) { return -kRise * at - kThick; };
            const auto how = [&](float at) { return facing(std::sin(at * kTurn), std::cos(at * kTurn), 0, kIsSide); };
            add(on_stair(a, kHole, top), how(a), a, 0);
            add(on_stair(b, kHole, top), how(b), b, 0);
            add(on_stair(b, kHole, edge(b)), how(b), b, top - edge(b));
            add(on_stair(a, kHole, edge(a)), how(a), a, top - edge(a));
        }
        const uint32_t front = facing(-std::cos(to * kTurn), std::sin(to * kTurn), 0, kIsFront);
        add(on_stair(to, kHole, top), front, 0, 0);
        add(on_stair(to, kWall, top), front, kWall - kHole, 0);
        add(on_stair(to, kWall, top - kRise), front, kWall - kHole, kRise);
        add(on_stair(to, kHole, top - kRise), front, 0, kRise);
        const uint32_t up = facing(0, 0, 1, kIsTop);
        for (int i = 0; i < kParts; i++) {
            const float a = from + static_cast<float>(i) / kParts, b = a + 1.0f / kParts;
            add(on_stair(a, kWall, top), up, kWall - kHole, a);
            add(on_stair(b, kWall, top), up, kWall - kHole, b);
            add(on_stair(b, kHole, top), up, 0, b);
            add(on_stair(a, kHole, top), up, 0, a);
        }
    }
    cut();
    quads_ = static_cast<uint32_t>(corners.size() / 4);
    mesh_ = graphics_.add_mesh(corners.data(), quads_);
}

void Stairwell::look(const Stage& rooms, const std::vector<Stand>& stands, int64_t time, bool steady, const TiltedCamera::Sides& more) {
    stair_ = rooms.stair;
    hero_ = place_of(stair_.walked, stair_.side);
    TiltedCamera::Shot shot;
    shot.x = -stair_.side * 4 + hero_.x * 0.15f;
    shot.y = -32;
    shot.z = hero_.z * 0.6f;
    shot.away = 360;
    shot.tilt = 29;
    constexpr double kPart = 0.875;  // of the game's picture
    shot.width = TiltedCamera::kWidth * kPart;
    shot.height = TiltedCamera::kHeight * kPart;
    camera_.take(shot);
    camera_.widen({more.left * kPart, more.top * kPart, more.right * kPart, more.bottom * kPart});

    stands_.clear();
    Place lit = hero_;
    float ahead = 4;  // His light goes before him,
    for (const Stand& one : stands) {
        if (!one.type->hero && !one.type->held) continue;
        constexpr double kFeet = 2;  // so far below his place his picture ends
        const float behind = stair_.behind[static_cast<size_t>(std::max<int>(one.hero, 0))];
        const bool is_first = behind <= 0;
        const Place at = is_first ? hero_ : place_of(stair_.walked - behind, stair_.side);
        if (one.type->lantern && (is_first || ahead > 0)) lit = at, ahead = -6;  // or it hangs at a belt, on the side that one sees from behind
        Stand stand = one;
        stand.level = kLevelUpper;
        stand.low = stand.tall = stand.raised = false;
        stand.inside = 0;
        stand.gate = nullptr;
        stand.wading = {};
        stand.middle = stand.x;
        stand.spot.aside = static_cast<double>(at.x) - stand.x;
        stand.spot.y = stand.spot.order = at.y;
        stand.spot.z = at.z;
        stand.spot.foot = stand.y + kFeet;
        stands_.push_back(stand);
    }
    std::stable_sort(stands_.begin(), stands_.end(), [](const Stand& one, const Stand& other) { return one.spot.order < other.spot.order; });

    const float next = stair_.next, beat = static_cast<float>(time % 100000), around = light_around(stair_.light), burns = light_on_him(stair_.light);
    Mood mood = mix(mood_of(stair_.from), mood_of(stair_.to), next);
    mood.ambient = mood.ambient * (0.34f * around);
    mood.key = {};
    mood.haze_strength = mood.beam_strength = 0;
    mood.leaves = mood.clouds = mood.panes = 0;
    mood.mist = 0;  // the stones here have none, and he would be pale before them
    mood.corners = 0.55f;
    mood.night = 0;
    const auto lamp = [](const Place& at, float reach, const Colour& colour, float halo) {
        Lamp light;
        light.x = at.x;
        light.y = at.y;
        light.z = at.z;
        light.reach = reach;
        light.colour = colour;
        light.halo = halo;
        return light;
    };
    const float flicker = steady ? 1 : 1 + 0.04f * std::sin(beat * 0.13f) + 0.03f * std::sin(beat * 0.31f + 1);
    const Colour above = brightest(paler(stair_.above), 1.7f * (1 - 0.5f * next)) * around;
    const Colour below = brightest(paler(stair_.below), 2.0f * (0.45f + 0.45f * next)) * around;
    Place from = on_stair(-7.5f, 84, 108);
    from.x *= -stair_.side;
    const std::vector<Lamp> lamps = {lamp(from, 250, above, 0),
                                     lamp({lit.x + stair_.side * ahead, lit.y + 6, lit.z + 14}, 104, Colour{1.45f, 1.10f, 0.74f} * (flicker * burns), 0),
                                     lamp({0, -20, hero_.z - 210}, 330, below, 0)};
    lighting_.set(mood, 0, lamps, time, burns);

    stage_.clear();
    stage_.spot.at = hero_;
    if (stair_.from == 12 && stair_.to == 13) {
        stage_.spot.inside = softly(stair_.light);
        stage_.spot.outside = Colour{1, 1, 1} * stage_.spot.inside;
    } else stage_.tint = Colour{1, 1, 1} * part_of(stair_.light, 0, 0.12f);
}

void Stairwell::draw(const Frame& frame) {
    if (!mesh_) build();
    graphics_.clear(0xff000000);
    graphics_.set_blending(false);
    graphics_.set_matrix(Graphics::kView, camera_.ground());
    graphics_.set_matrix(Graphics::kProjection, camera_.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_shader(shaders_[ShaderSet::kStairwell]);
    constexpr int kLights = 3;
    float places[4 * kLights], colours[3 * kLights];
    for (int i = 0; i < kLights; i++) {
        const Lamp& lamp = lighting_.lamps().at(i);
        const float place[4] = {lamp.x, lamp.y, lamp.z, 1 / lamp.reach}, colour[3] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue};
        std::copy_n(place, 4, places + 4 * i);
        std::copy_n(colour, 3, colours + 3 * i);
    }
    put(graphics_, "LightAt", places);
    put(graphics_, "LightOf", colours);
    const Mood& mood = lighting_.mood();
    put(graphics_, "Ambient", mood.ambient * mood.exposure);
    put(graphics_, "Side", -stair_.side);
    put(graphics_, "Hero", {hero_.x, hero_.y, hero_.z, stands_.empty() ? 0.0f : 22.0f});
    const Colour& upper = stone_of(stair_.from);
    const Colour& lower = stone_of(stair_.to);
    const Colour light = paler(stair_.below);
    const Colour deep = brightest({light.red * lower.red, light.green * lower.green, light.blue * lower.blue}, (0.16f + 0.22f * stair_.next) * light_around(stair_.light));
    put(graphics_, "Below", {deep.red, deep.green, deep.blue, 620});
    put(graphics_, "StoneAbove", {upper.red, upper.green, upper.blue});
    put(graphics_, "StoneBelow", {lower.red, lower.green, lower.blue});
    const auto eye = frame.camera.eye();
    put(graphics_, "LastStair", {eye.x,eye.y,eye.z,stair_.from == 12 && stair_.to == 13 ? stair_.walked : -1.0f});
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    graphics_.draw_mesh(mesh_, 0, quads_, graphics_.plain().texture);
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
}

}  // namespace beyond
