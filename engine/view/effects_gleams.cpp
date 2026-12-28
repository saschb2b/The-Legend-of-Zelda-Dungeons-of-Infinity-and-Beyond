// The sparks of what is polished: a lamp that it mirrors into the eye (gleam.h). The game says when, the lamps say where.
#include <algorithm>
#include <cmath>

#include "view/effects.h"

namespace beyond {

namespace {

float sum_of(const Colour& colour) { return colour.red + colour.green + colour.blue; }

// The same colour as bright as one can show it, but for a part of white: a lamp is brighter than its colour.
Colour dazzling(const Colour& colour) {
    constexpr float kWhite = 0.35f;
    const float most = std::max({colour.red, colour.green, colour.blue, 0.01f});
    return colour * ((1 - kWhite) / most) + Colour{kWhite, kWhite, kWhite};
}

}  // namespace

Particle Effects::on_round(const Particle& middle, float round, const Gleam::Way& way) const {
    // The same way in the room: each of its three is as much of the way as it shows to the eye.
    const auto part = [&](const Gleam::Way& one) { return (one.across * way.across + one.down * way.down + one.ahead * way.ahead) * round; };
    Particle place = middle;
    place.x += part(way_on_card(camera_, 1, 0, 0));
    place.y += part(way_on_card(camera_, 0, 1, 0));
    place.z += part(way_on_card(camera_, 0, 0, 1));
    return place;
}

Particle Effects::before(const Sight& sight, Particle place) {
    place.depth.level = sight.level;
    place.depth.row = static_cast<float>(sight.order) + 1 - place.y;
    return place;
}

Effects::Mirrored Effects::mirrored_in(const Particle& middle, float round, const Gleam::Way* last) const {
    constexpr float kFaint = 0.10f, kNear = 0.4f, kOutside = 5;  // what arrives of a lamp that one still sees in it, how far a light wanders between two pictures, and pixels
    constexpr float kHung = 0.8f;  // A lamp counts as if it hung so much higher, or else its light would lie at the rim. The shader of the ball does the same (to_glow).
    Mirrored seen{Gleam::kDrawn, {1, 1, 1}};
    if (last) seen.way = *last;
    float best = kFaint;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting_.lamps().at(i);
        const Lamp::Arrival arrival = lamp.arrive(middle.x, middle.y, middle.z);
        const float aside = std::hypot(arrival.across, arrival.down), up = lamp.z - middle.z, far = std::hypot(aside, up), much = arrival.part * sum_of(lamp.colour);
        if (much <= best || far < round + kOutside) continue;  // The game has a lamp in some of these things: it shines out of them, not in them.
        const float high = up + kHung * aside, whole = std::max(std::hypot(aside, high), 0.01f);
        const Gleam::Way way = Gleam::mirrored(way_on_card(camera_, arrival.across / whole, arrival.down / whole, high / whole));
        if (last && std::hypot(way.across - last->across, way.down - last->down) > kNear) continue;
        best = much;
        seen = {way, dazzling(lamp.colour), true};
    }
    return seen;
}

bool Effects::follow_gleam(Sight& spark) {
    enum { kWhose, kBeat, kAcross, kDown };  // of what is held
    constexpr double kMoves = 12;            // pixels that such a thing moves at most between two pictures
    // Whose turn in this picture is yet to come is found where it was in the last one. `far` is below 0 for what is too far away.
    const auto nearest = [&](const auto& far) {
        const Polished* best = nullptr;
        double least = 0;
        for (const std::vector<Polished>* const things : {&polished_, &was_polished_}) {
            for (const Polished& thing : *things) {
                const double way = far(thing);
                if (way < 0 || (best && way >= least)) continue;
                best = &thing;
                least = way;
            }
            if (best) return best;
        }
        return best;
    };
    const Polished* thing = nullptr;
    if (spark.age == 0) {
        thing = nearest([&](const Polished& one) {
            const double across = std::fabs(spark.instance->x - one.x), down = std::fabs(spark.instance->y - one.y);
            return across > one.reach || down > one.reach ? -1 : std::hypot(across, down);
        });
        if (!thing) return false;
        spark.held[kWhose] = 1 + static_cast<float>(static_cast<int>(thing->x + thing->y * 7) & 255);
        spark.held[kBeat] = static_cast<float>(steps_ / thing->every % 100000);
    } else if (spark.held[kWhose] > 0) {
        thing = nearest([&](const Polished& one) {
            const double way = std::hypot(one.middle.x - spark.middle.x, one.middle.y - spark.middle.y, one.middle.z - spark.middle.z);
            return way > kMoves ? -1 : way;
        });
    } else {
        return false;
    }
    const float part = static_cast<float>(spark.age) / Gleam::kLasts;
    const Gleam::Beat beat = Gleam::beat(static_cast<int64_t>(spark.held[kBeat]), static_cast<int>(spark.held[kWhose]));
    if (part >= 1 || beat.size <= 0 || !thing) return true;
    const float across = spark.held[kAcross], down = spark.held[kDown];
    const Gleam::Way last{across, down, std::sqrt(std::max(1 - across * across - down * down, 0.0f))};
    const Mirrored light = mirrored_in(thing->middle, thing->round, spark.age > 0 ? &last : nullptr);
    spark.middle = thing->middle;
    spark.held[kAcross] = light.way.across;
    spark.held[kDown] = light.way.down;
    Particle glint = on_round(thing->middle, thing->round * thing->inside, light.way);
    glint.shape = Particle::kGlint;
    glint.light = Particle::kShines;
    glint.depth.row += thing->middle.y - glint.y;  // on the thing, and behind all that stands before that
    glint.size = thing->round * beat.size;
    glint.seed = Particle::turned(beat.turn);
    glint.torn = std::max(Gleam::rays(part), 0.01f);
    glint.strength = Gleam::bright(part);
    glint.colour = glint.last = light.colour;
    show(glint);
    return true;
}

}  // namespace beyond
