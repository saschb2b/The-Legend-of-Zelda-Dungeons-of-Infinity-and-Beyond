// From under a roof into the open and back, the greeting of every floor, and the pond into which he throws gems.
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kGemLight = 92, kWaterLight };  // see Stage::add
constexpr float kRound = 6.2832f;
constexpr Colour kWhite{1, 1, 1}, kSun{1.00f, 0.82f, 0.50f}, kMoon{0.42f, 0.56f, 0.92f}, kWater{0.52f, 0.78f, 1.00f}, kDrops{0.70f, 0.92f, 0.98f};

}  // namespace

// Whether the day is behind a door of the room in which he is.
bool Staging::leads_out(const Door& door) const {
    constexpr double kBeyond = 120;  // pixels from its middle, and that is in the next room
    const RoomModel* const here = rooms_.current();
    if (!here || here->relief.meadow || door.secret) return false;
    const double x = door.x + 16, y = door.y + 12;
    if (here != rooms_.room_at(x - door.across * 24, y - door.down * 24)) return false;
    if (read(find(kLink), "House_Inside") > 0.5) return true;
    const RoomModel* const there = rooms_.room_at(x + door.across * kBeyond, y + door.down * kBeyond);
    return there && there->relief.meadow;
}

// The eyes need a moment: in the open everything is a little too bright at first, and under a roof too dark. Where the camera goes from one to the
// other this begins on the way, and it is strongest in its middle, where one looks past both. Both rooms stay to be seen in it, as in the game.
void Staging::step_out() {
    constexpr double kAcross = 256, kDown = 240;  // from one room to the next
    const RoomModel* const room = rooms_.current();
    const RoomModel* const next = rooms_.next();
    if (!room) return;
    if (next && next->relief.meadow != room->relief.meadow) {
        Instance* const camera = find(kCamera);
        const double x = read(camera, "TransitionEndX") - read(camera, "X"), y = read(camera, "TransitionEndY") - read(camera, "Y");
        const float way = static_cast<float>(1 - std::clamp(std::max(std::fabs(x) / kAcross, std::fabs(y) / kDown), 0.0, 1.0));
        const float hides = softly(part_of(way, 0, 0.5f)) * (1 - softly(part_of(way, 0.56f, 1)));
        next->relief.meadow ? dazzle(way, hides) : darken(way, hides);
    }
    const int open = room->relief.meadow ? 1 : 0;
    if (under_sky_ >= 0 && open != under_sky_ && floor() == last_floor_) (open ? blinded_ : dims_).part = 1;
    under_sky_ = open;
    last_floor_ = floor();
    blinded_.go(false, 1, 120);
    dims_.go(false, 1, 130);
    if (blinded_.part > 0) dazzle(blinded_.part, 0);
    if (dims_.part > 0) darken(dims_.part, 0);
}

// The day: it comes in where he goes out, and mist and petals with it, until they hide all else. At night it is the other way round: who comes from the lamps of a house
// finds it dark at first.
void Staging::dazzle(float part, float hides) {
    const Hour now = hour();
    const float much = softly(part), night = 1 - outshines(now);
    stage_.light = both(stage_.light, mix(kWhite, mix(Colour{1.12f, 1.09f, 1.02f}, {0.66f, 0.68f, 0.76f}, night), much));
    dissolve(mix(0.85f * softly(std::min(part * 1.6f, 1.0f)), 0.80f, hides), mix(kSun, kMoon, now.dark));
    stage_.edges.area = floor();
    stage_.edges.closes = 0.55f * hides;
    stage_.veil = {both(Colour{1.00f, 0.90f, 0.70f}, mist_beside_noon(now)), mix(0.24f * much * much * (1 - night), 0.34f, hides), 0, mix(620, 420, hides)};
}

// And who comes in from the night finds a lit room bright.
void Staging::darken(float part, float hides) {
    const float much = softly(part), night = 1 - outshines(hour());
    stage_.light = both(stage_.light, mix(kWhite, mix(Colour{0.46f, 0.44f, 0.56f}, {1.10f, 1.05f, 0.96f}, night), much));
    stage_.lamps *= 1 - 0.30f * much * (1 - night);
    stage_.tint = both(stage_.tint, mix(kWhite, {0.70f, 0.67f, 0.82f}, hides));
}

// The mist before the lens has the light of the hour. Under a roof there is none of that.
void Staging::light_edges() {
    constexpr int kVillage = 6;
    if (stage_.edges.area == kVillage) stage_.edges.light = both(stage_.edges.light, mist_beside_noon(hour()));
}

// When a stair has brought him to another floor, its own air comes in at the edges, and what is in it drifts past.
void Staging::greet() {
    constexpr float kStays = 300;
    if (arrives_.part > 0 && arrives_.part < 0.75f && !saves()) greets_.part = 1;
    else greets_.go(false, 1, kStays);
    if (greets_.part <= 0 || arrives_.part > 0.75f) return;
    // Some halls have none where it is dark. It would be all that one sees there.
    const RoomModel* const here = rooms_.room_at(hero_.x, hero_.y);
    if (here && here->hall && !here->hall->greets && rooms_.level().is_dark(here->index)) return;
    // Nothing shines on it, so it stays dark, or it would look like smoke in front of the black around a room.
    dissolve(0.50f * softly(std::min(greets_.part * 1.8f, 1.0f)) * (1 - softly(part_of(arrives_.part, 0.30f, 0.75f))), {});
}

// A gem sinks, and the water has its light for a moment. After the second one somebody comes for them: the hall goes dark, the water begins
// to shine from below, rings run over it, and up he comes.
void Staging::bargain() {
    constexpr int kGems = 14;       // the game's number of their kind
    constexpr float kGlows = 90;    // pictures that one can still be seen
    if (Instance* const gem = find(kGem)) {
        const Place at = place_of(*gem);
        gem_ = {{at.x, static_cast<float>(read(gem, "y_base", gem->y)), at.z}, light_of_find(kGems, static_cast<int>(read(gem, "Index"))), true, 1000};
    } else if (gem_.flies) {
        gem_.flies = false;
        if (find(kWaterSplash)) {
            gem_.age = 0;
            splash(gem_.at, 14, 0.8f, mix(kDrops, gem_.colour, 0.35f));
            for (int i = 0; i < 3; i++) add_ripple(gem_.at, -11 * i, mix(kDrops, gem_.colour, 0.5f), 0.7f);
        }
    }
    if (static_cast<float>(gem_.age) < kGlows) {
        const float age = static_cast<float>(gem_.age++), strong = part_of(age, 0, 6) * (1 - softly(part_of(age, 16, kGlows)));
        stage_.add(kGemLight, {gem_.at.x, gem_.at.y + 4, gem_.at.z}, 5, 74, gem_.colour * (1.7f * strong), 0.06f, Stage::kShadesOfThings);
        stage_.glows.push_back({Glow::kPool, gem_.at, mix(7, 34, part_of(age, 0, kGlows)), 1, gem_.colour * (0.85f * strong)});
    }

    Instance* const zora = find(kZora);
    rises_.go(zora, 70, 80);
    if (!zora && deep_.is_up) splash(deep_.at, 26, 1.1f, kDrops);
    if (!zora) deep_.is_up = false;
    if (rises_.part <= 0) return;
    if (zora) deep_.at = place_of(*zora);
    const Place& at = deep_.at;
    const bool is_up = zora && read(zora, "Emerged") > 0.5;
    if (is_up && !deep_.is_up) {
        splash(at, 54, 1.7f, kDrops);
        for (int i = 0; i < 4; i++) add_ripple(at, -7 * i, kDrops, 1.0f);
        deep_.is_up = true;
    }
    const float there = rises_.soft(), time = static_cast<float>(time_ % 100000), breath = 1 + 0.08f * std::sin(time * 0.06f);
    const float waits = deep_.is_up ? 0.55f : 1.0f;
    // The hall keeps its own warm light, only less of it, and that of the water is the other one.
    stage_.light = both(stage_.light, mix(kWhite, {0.74f, 0.74f, 0.77f}, there));
    stage_.lamps *= 1 - 0.30f * there;
    stage_.near = std::max(stage_.near, 1 + 0.10f * there);
    Spotlight spot;
    spot.at = {at.x, at.y + 6, at.z + 6};
    spot.reach = mix(430, 206, there);
    spot.edge = 0.9f;
    spot.outside = mix(kWhite, {0.62f, 0.61f, 0.64f}, there);
    spot.blur = 0.35f * there;
    stage_.show(spot);
    dissolve(0.65f * there, kWater * 0.7f);
    stage_.add(kWaterLight, {at.x, at.y + 10, at.z}, deep_.is_up ? 26.0f : 4.0f, 104, mix(kWater, kWhite, 0.45f) * (1.0f * there * breath), 0.04f, Stage::kShadesOfThings);
    stage_.glows.push_back({Glow::kPool, at, mix(16, 66, there), 1, kWater * (0.12f * there * breath * waits)});
    shine_behind(zora, {Glow::kRise, {at.x, at.y + 6, at.z}, 34, 70, kWater * (0.10f * there * breath * waits)});
    if (!zora || deep_.is_up) return;
    if (time_ % 4 == 0) splash({sparks_.around(at.x, 14), sparks_.around(at.y, 8), at.z}, 1, 0.5f + 0.5f * there, kDrops);
}

// Drops fly up from the water and fall back.
void Staging::splash(const Place& at, int count, float much, const Colour& colour) {
    for (int i = 0; i < count; i++) {
        const float turn = sparks_.between(0, kRound), far = std::sqrt(sparks_.chance());
        Particle drop;
        drop.shape = Particle::kGrain;  // it is water, and no light
        drop.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        drop.x = at.x + std::cos(turn) * 9 * far * much;
        drop.y = at.y + std::sin(turn) * 5 * far * much;
        drop.z = at.z + 1;
        drop.across = std::cos(turn) * far * sparks_.between(0.2f, 0.9f) * much;
        drop.down = std::sin(turn) * far * sparks_.between(0.1f, 0.5f) * much;
        drop.up = sparks_.between(0.9f, 2.3f) * much;
        drop.weight = 0.075f;
        drop.life = static_cast<int>(2 * drop.up / drop.weight) + 1;
        drop.size = sparks_.between(0.35f, 1.0f);
        drop.fades = 0.12f;
        drop.strength = 0.75f;
        drop.colour = drop.last = colour * sparks_.between(0.6f, 1.0f);
        sparks_.add(drop, 0.7f);
    }
}

// A ring that runs over the water.
void Staging::add_ripple(const Place& at, int age, const Colour& colour, float strong) {
    Particle ring;
    ring.shape = Particle::kRing;
    ring.light = Particle::kShines;
    ring.x = at.x;
    ring.y = at.y;
    ring.z = at.z + 0.5f;
    ring.age = age;
    ring.size = 3;
    ring.grows = 0.62f;
    ring.life = 62;
    ring.opens = 3;
    ring.fades = 0.95f;
    ring.strength = 0.5f * strong;
    ring.colour = ring.last = colour;
    sparks_.add(ring);
}

}  // namespace beyond
