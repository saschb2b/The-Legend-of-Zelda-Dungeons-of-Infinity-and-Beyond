#include "view/stage.h"

#include <cmath>

namespace beyond {

namespace {
float light_of(const Colour& colour) { return (colour.red + colour.green + colour.blue) / 3; }
// How strongly a fire burns so far away from the place around which they do.
float burnt_at(float until, float far) {
    constexpr float kSoft = 26;
    return softly(part_of(until - far, 0, kSoft));
}
}  // namespace

Spotlight mix(const Spotlight& from, const Spotlight& to, float part) {
    Spotlight mixed = to;
    mixed.reach = mix(from.reach, to.reach, part);
    mixed.high = mix(from.high, to.high, part);
    mixed.edge = mix(from.edge, to.edge, part);
    mixed.inside = mix(from.inside, to.inside, part);
    mixed.outside = mix(from.outside, to.outside, part);
    mixed.blur = mix(from.blur, to.blur, part);
    mixed.grey = mix(from.grey, to.grey, part);
    mixed.warm = mix(from.warm, to.warm, part);
    return mixed;
}

void Stage::clear() {
    std::vector<Light> no_lights = std::move(lights);
    std::vector<Way> no_ways = std::move(ways);
    std::vector<Tint> no_tints = std::move(tints);
    std::vector<Glow> no_glows = std::move(glows);
    std::vector<Particle> no_sparks = std::move(sparks);
    std::vector<Fairy> no_fairies = std::move(fairies);
    std::vector<float> none_burnt = std::move(burnt);
    *this = {};
    // They keep their memory.
    lights = std::move(no_lights);
    ways = std::move(no_ways);
    tints = std::move(no_tints);
    glows = std::move(no_glows);
    sparks = std::move(no_sparks);
    fairies = std::move(no_fairies);
    burnt = std::move(none_burnt);
    lights.clear();
    ways.clear();
    tints.clear();
    glows.clear();
    sparks.clear();
    fairies.clear();
    burnt.clear();
}

void Stage::give_back(const Rooms& before, float kept) {
    back = mix(before.back, back, kept);
    lamps = mix(before.lamps, lamps, kept);
    saturation = mix(before.saturation, saturation, kept);
    corners = mix(before.corners, corners, kept);
    edges.much = mix(before.mist, edges.much, kept);
    near = before.near;
    low = before.low;
    light = mix(before.light, light, kept);
    tint = mix(before.tint, tint, kept);
    spot.outside = mix(before.spot.outside, spot.outside, kept);
    spot.inside = mix(before.spot.inside, spot.inside, kept);
    spot.blur = mix(before.spot.blur, spot.blur, kept);
    spot.grey = mix(before.spot.grey, spot.grey, kept);
    spot.warm = mix(before.spot.warm, spot.warm, kept);
}

float Stage::fire_at(double x, double y) const { return burnt_at(fires, std::hypot(static_cast<float>(x) - spot.at.x, static_cast<float>(y) - spot.at.y)); }

float Stage::glow_at(double x, double y) const {
    if (burnt.empty()) return fire_at(x, y);
    const float far = std::hypot(static_cast<float>(x) - spot.at.x, static_cast<float>(y) - spot.at.y);
    float all = static_cast<float>(kGlows - static_cast<int>(burnt.size()));
    for (const float one : burnt) all += burnt_at(one, far);
    return std::max(fire_at(x, y), all / static_cast<float>(kGlows));
}

bool Stage::has_better(double x, double y) const {
    return instead.near > 0 && std::hypot(static_cast<float>(x) - instead.x, static_cast<float>(y) - instead.y) < instead.near;
}

Colour Stage::tint_at(double x, double y) const {
    constexpr float kNear = 10;
    for (const Tint& one : tints) {
        if (std::hypot(static_cast<float>(x) - one.x, static_cast<float>(y) - one.y) < kNear) return one.colour;
    }
    return {1, 1, 1};
}

Stage::Squares::Count Stage::Squares::in(float width, float height) const {
    constexpr float kFinest = 0.644f;
    const float twice = std::max(std::log2(wide / kFinest), 0.0f), times = std::floor(twice), across = width / (kFinest * std::exp2(times));
    return {across, across * height / width, softly(twice - times)};
}

void Stage::show(const Spotlight& spotlight) {
    const auto takes = [](const Spotlight& one) { return 2 - light_of(one.outside) - one.inside + one.blur + one.grey; };
    if (takes(spotlight) > takes(spot)) spot = spotlight;
}

void Stage::add(int name, const Place& at, float over, float reach, const Colour& colour, float halo, Shades shades, int own) {
    Lamp lamp;
    lamp.x = at.x;
    lamp.y = at.y;
    lamp.z = at.z + over;
    lamp.reach = reach;
    lamp.colour = colour;
    lamp.halo = halo;
    lamp.casts = shades != kNoShades;
    lamp.own = own;
    lamp.on_scenery = shades == kShadesOfThings || shades == kThroughWalls;
    lamp.enters = shades == kThroughWalls;
    lamp.unseen = shades == kAllShades && halo <= 0;
    if (lamp.sum() > 0.01f) lights.push_back({name, lamp});
}

bool Stage::is_plain() const {
    constexpr float kNothing = 0.004f;
    return light_of(spot.outside) > 1 - kNothing && std::fabs(spot.inside - 1) < kNothing && spot.blur < kNothing && spot.grey < kNothing &&
        veil.much < kNothing && squares.much < kNothing;
}

bool Stage::is_black() const { return spot.inside <= 0 && light_of(spot.outside) <= 0 && edges.much <= 0 && veil.much <= 0 && stair.light <= 0; }

float Stage::beside(float edge) const {
    constexpr float kMist = 0.3f, kDark = 0.12f, kGone = 0.5f;
    if (stair.light > 0) return softly(stair.light);
    const float left = mix(spot.inside, light_of(spot.outside), softly(part_of(edge, 1 - spot.edge, 1))) * light_of(tint);
    return part_of(left * (1 - part_of(squares.gone, 0, kGone)), 0, kDark) * (1 - softly(part_of(edges.much, 0, kMist)));
}

}  // namespace beyond
