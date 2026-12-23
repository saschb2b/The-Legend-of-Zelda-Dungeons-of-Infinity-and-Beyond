#include "view/stage.h"

#include <cmath>

namespace beyond {

namespace {
float light_of(const Colour& colour) { return (colour.red + colour.green + colour.blue) / 3; }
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
    std::vector<Glow> no_glows = std::move(glows);
    *this = {};
    // They keep their memory.
    lights = std::move(no_lights);
    glows = std::move(no_glows);
    lights.clear();
    glows.clear();
}

void Stage::show(const Spotlight& spotlight) {
    const auto takes = [](const Spotlight& one) { return 2 - light_of(one.outside) - one.inside + one.blur + one.grey; };
    if (takes(spotlight) > takes(spot)) spot = spotlight;
}

void Stage::add(int name, const Place& at, float over, float reach, const Colour& colour, float halo, Shades shades) {
    Lamp lamp;
    lamp.x = at.x;
    lamp.y = at.y;
    lamp.z = at.z + over;
    lamp.reach = reach;
    lamp.colour = colour;
    lamp.halo = halo;
    lamp.casts = shades != kNoShades;
    lamp.on_scenery = shades == kShadesOfThings;
    if (lamp.sum() > 0.01f) lights.push_back({name, lamp});
}

bool Stage::is_plain() const {
    constexpr float kNothing = 0.004f;
    return light_of(spot.outside) > 1 - kNothing && std::fabs(spot.inside - 1) < kNothing && spot.blur < kNothing && spot.grey < kNothing &&
        veil.much < kNothing && std::fabs(turn) < kNothing;
}

}  // namespace beyond
