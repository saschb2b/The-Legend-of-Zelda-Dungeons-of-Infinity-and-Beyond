// What lies on the floors of an area: dust, sand, soot or water. Whoever steps, slides, falls or strikes there stirs that up. So the same
// event looks alike everywhere, and still belongs to its place.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/effects.h"

namespace beyond {

namespace {

// What the walls of an area are made of in the game's drawings (tones.h makes of it what they are here), and what lies on its stones. That may
// be wet, or still glow.
struct Surroundings {
    Colour wall, dust;
    bool wet = false, hot = false;
};
constexpr Surroundings kAreas[] = {
    {{0.55f, 0.52f, 0.48f}, {0.66f, 0.62f, 0.54f}},               // the forest
    {{0.55f, 0.48f, 0.24f}, {0.72f, 0.66f, 0.59f}},               // the castle,
    {{0.40f, 0.37f, 0.54f}, {0.66f, 0.62f, 0.66f}},               // its basement
    {{0.43f, 0.43f, 0.50f}, {0.66f, 0.66f, 0.70f}},               // and its prison
    {{0.50f, 0.50f, 0.50f}, {0.76f, 0.70f, 0.60f}},               // the catacombs
    {{0.40f, 0.37f, 0.54f}, {0.58f, 0.62f, 0.60f}, true},         // the sewers
    {{0.60f, 0.55f, 0.45f}, {0.76f, 0.68f, 0.54f}},               // the village
    {{0.60f, 0.48f, 0.39f}, {1.12f, 0.95f, 0.66f}},               // the lair under the sand
    {{0.32f, 0.47f, 0.34f}, {0.78f, 0.74f, 0.58f}},               // the ruins
    {{0.30f, 0.34f, 0.72f}, {0.66f, 0.74f, 0.86f}, true},         // the Water Temple
    {{0.48f, 0.37f, 0.27f}, {0.36f, 0.31f, 0.30f}, false, true},  // the mines
    {{0.46f, 0.46f, 0.46f}, {0.76f, 0.80f, 0.88f}},               // the tower
    {{0.46f, 0.46f, 0.46f}, {0.62f, 0.56f, 0.72f}},               // the fortress
    {{0.46f, 0.46f, 0.46f}, {0.50f, 0.38f, 0.54f}},               // and what lies behind it
};

const Surroundings& area(int floor) { return kAreas[std::clamp(floor, 0, static_cast<int>(std::size(kAreas)) - 1)]; }

Colour dust_on(Matter::Kind matter, int floor) {
    switch (matter) {
        case Matter::kSand: return {1.18f, 1.02f, 0.72f};
        case Matter::kGrass:
        case Matter::kLeaves: return {0.55f, 0.58f, 0.38f};
        case Matter::kEarth: return {0.64f, 0.52f, 0.38f};
        case Matter::kWood:
        case Matter::kVarnish: return {0.72f, 0.62f, 0.50f};
        default: return area(floor).dust;
    }
}

bool is_stone(Matter::Kind matter) {
    switch (matter) {
        case Matter::kSand:
        case Matter::kGrass:
        case Matter::kLeaves:
        case Matter::kEarth:
        case Matter::kWood:
        case Matter::kVarnish: return false;
        default: return true;
    }
}

}  // namespace

Colour Effects::as_there(const Particle& place, const Colour& drawn, Matter::Kind matter) const {
    return toned(lighting_.room_at(place.x, place.y).tone, drawn, matter);
}

Colour Effects::colour_of_walls(const Particle& place) const { return as_there(place, area(rooms_.floor()).wall, Matter::kStone); }

// It is as bright as ever.
Colour Effects::cloud_there(const Particle& place, const Colour& drawn, Matter::Kind matter) const {
    const auto light_of = [](const Colour& colour) { return colour.red * 0.30f + colour.green * 0.59f + colour.blue * 0.11f; };
    const Colour there = as_there(place, drawn, matter);
    return there * (light_of(drawn) / std::max(light_of(there), 0.01f));
}

Colour Effects::dust_of(const Particle& place) const {
    const Matter::Kind matter = rooms_.matter_at(place.x, place.y, place.depth.low);
    return cloud_there(place, dust_on(matter, rooms_.floor()), matter);
}

// The same where it has clotted: darker than what flies about.
Colour Effects::crumbs_of(const Particle& place) const { return dust_of(place) * 0.62f; }

bool Effects::is_wet(const Particle& place) const {
    return is_water(place.x, place.y) || (area(rooms_.floor()).wet && is_stone(rooms_.matter_at(place.x, place.y, place.depth.low)));
}

// So many clouds of it, or drops where it is wet, fly so far. `size` is half as wide as one of them.
void Effects::stir_up(const Particle& from, int count, float far, float size, float strength) {
    constexpr int kBlow = 4;  // from so many on something has struck the floor
    if (is_water(from.x, from.y)) return add_drops(from, count + 1, far, size * 2.5f, water_of(from));
    if (is_wet(from)) {
        constexpr Colour kDrop{0.56f, 0.70f, 0.78f}, kMist{0.80f, 0.90f, 0.98f};
        add_drops(from, count + 1, far, size * 2, kDrop);
        if (count >= kBlow) add_dust(from, count / 2, far, size, kMist, strength * 0.45f);
        return;
    }
    add_dust(from, count, far, size, dust_of(from), strength);
    const bool on_embers = area(rooms_.floor()).hot && is_stone(rooms_.matter_at(from.x, from.y, from.depth.low));
    if (!on_embers || count < kBlow) return;
    for (int i = many(static_cast<float>(count) * 0.5f); i > 0; i--) {
        Particle ember = from;
        ember.x += around(0, far * 0.5f);
        ember.y += around(0, far * 0.3f);
        add_ember(ember, {1.20f, 0.52f, 0.16f}, between(0.3f, 0.9f));
    }
}

void Effects::blow_out(const Particle& middle, float wide, float deep, int count, float far, float size, float strength) {
    constexpr float kRound = 6.28318f;
    const int most = many(static_cast<float>(count));
    for (int i = 0; i < most; i++) {
        const float way = kRound * (static_cast<float>(i) + chance()) / static_cast<float>(most);
        Particle edge = middle;
        edge.x += std::cos(way) * wide;
        edge.y += std::sin(way) * deep;
        edge.depth.row = std::sin(way) * deep;
        if (!is_wet(edge)) roll_dust(edge, way, far, size, dust_of(edge), strength);
        else if (i % 4 == 0) stir_up(edge, 1, far * 0.7f, size * 0.6f, strength);
    }
}

}  // namespace beyond
