// Enemies: what hits them, how they come out of the floor and go back, how they land, and how they end.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"

namespace beyond {

namespace {

// What they do, as the game counts it.
enum Doing { kWakes = 1, kWalks = 3, kShoots = 7, kSleeps = 8, kKnockedBack = 10 };
// With what the player hits. The rest has an effect of its own there.
enum Weapon { kHookshot = 4, kSwordBeam = 8 };

constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr Colour kBlow{1.25f, 1.08f, 0.76f}, kStroke{0.36f, 0.64f, 1.20f};

}  // namespace

// Whatever is an enemy. One without a picture waits below the floor, and no shadow shall tell where.
bool Effects::watch_enemy(Sight& sight) {
    float &before = sight.held[0], &was_high = sight.held[1], &highest = sight.held[2], &struck = sight.held[3];
    const int doing = read_whole(sight.instance->find(known_.state), 0);
    const float high = static_cast<float>(read(sight, known_.height)), size = std::clamp(static_cast<float>(read(sight, known_.size, 2)), 0.0f, 3.0f);
    const Particle foot = at(sight, sight.instance->x, sight.instance->y + high);
    if (sight.age > 0) {
        if (doing == kKnockedBack && static_cast<int>(before) != kKnockedBack && strike(sight)) struck = 1;
        if (struck > 0) show_blow(sight, struck);
        // It slides over the floor.
        const float far = static_cast<float>(std::hypot(sight.x - sight.last_x, sight.y - sight.last_y));
        if (doing == kKnockedBack && high < 1 && far > 1.5f && now(sight, 3)) stir_up(foot, 1, 5, 1.6f, 0.30f);
        constexpr float kJump = 7;  // what hops all the time makes no dust
        if (high <= 0 && was_high > 0 && highest > kJump) stir_up(foot, 4 + static_cast<int>(size * 2), 7 + 4 * size, 1.4f + 0.5f * size, 0.34f);
    }
    wade(sight);
    if (doing == kIsFrozen) chill(sight, static_cast<int>(before) != kIsFrozen);
    highest = high > 0 ? std::max(highest, high) : 0;
    sight.flies = high > 0;
    if (sight.flies) {
        const Pixel from = pixel_of(*sight.instance, -1, -1), to = pixel_of(*sight.instance, 1, 1);
        sight.drawn = {static_cast<float>(from.x), static_cast<float>(from.y), static_cast<float>(to.x), static_cast<float>(to.y)};
    }
    was_high = high;
    before = static_cast<float>(doing);
    return sight.instance->sprite != no_sprite_;
}

// Fire, sparkles and clouds lie on the picture of whoever burns, is frozen or becomes something else. The floor in their row is not below him if he
// flies: it is further back, and may be behind a wall. So they are where he is, and in front of him.
void Effects::lift(const Sight& effect, double x, double y, Particle& place, Fate fate) const {
    const float at_x = static_cast<float>(effect.instance->x), at_y = static_cast<float>(effect.instance->y);
    const Sight* whose = nullptr;
    float nearest = 0;
    for (const Sight& sight : sights_) {
        const Rectangle& drawn = sight.drawn;
        if (!sight.flies || (fate != kAny && static_cast<int>(sight.held[0]) != fate)) continue;
        if (at_x < drawn.left || at_x > drawn.right || at_y < drawn.top || at_y > drawn.bottom) continue;
        const float far = std::hypot(at_x - (drawn.left + drawn.right) / 2, at_y - (drawn.top + drawn.bottom) / 2);
        if (whose && far >= nearest) continue;
        whose = &sight;
        nearest = far;
    }
    if (!whose) return;
    const float row = place.depth.row;
    place = on(*whose, x, y);
    place.depth.row = std::max(row, static_cast<float>(whose->order - whose->row) + 1);
}

// The cut that a blow leaves for a moment. `age` is in steps from 1 on, and 0 again when it is over.
void Effects::show_blow(const Sight& sight, float& age) {
    constexpr float kLasts = 9, kFar = 12, kSlant = 0.9f;
    const float part = age / kLasts, way = std::atan2(static_cast<float>(read(sight, known_.hit_down)), static_cast<float>(read(sight, known_.hit_across))) + kSlant;
    Particle one = middle_of(sight), other = one;
    one.depth.row = 9;
    const float tip = std::min(0.35f + part * 1.6f, 1.0f) * kFar, tail = kFar * (1 - 2 * std::max(part - 0.35f, 0.0f));
    one.x += std::cos(way) * tail;
    one.z -= std::sin(way) * tail * kUpright;
    other.x -= std::cos(way) * tip;
    other.z += std::sin(way) * tip * kUpright;
    show_stroke(one, other, 1.7f * (1 - part * 0.6f), kBlow, 1 - part * part);
    age += static_cast<float>(passed_);
    if (age > kLasts) age = 0;
}

// Sparks fly from where the blow has met it, on the side from which it came. False if something else has hurt it.
bool Effects::strike(const Sight& sight) {
    const int weapon = static_cast<int>(read(sight, known_.weapon, -1));
    if (weapon < 0 || (weapon > kHookshot && weapon != kSwordBeam)) return false;
    const float across = static_cast<float>(read(sight, known_.hit_across)), down = static_cast<float>(read(sight, known_.hit_down));
    Particle place = middle_of(sight);
    place.x -= across * 3;
    place.depth.row = 8;
    add_flash(place, 13, 8, {1.2f, 0.92f, 0.60f}, 0.55f);
    if (sight.armed) add_cold_sparks(place, 6, 3.2f);
    const float way = std::atan2(down, across);
    for (int i = many(10); i > 0; i--) {
        Particle spark = place;
        spark.shape = Particle::kStreak;
        spark.light = Particle::kShines;
        const float to = way + around(0, 0.85f), fast = between(0.8f, 2.5f);
        spark.across = std::cos(to) * fast;
        spark.down = std::sin(to) * fast * 0.5f;
        spark.up = between(0.1f, 1.7f) - std::sin(to) * fast * 0.5f;
        spark.weight = 0.14f;
        spark.drag = 0.06f;
        spark.bounce = 0.4f;
        spark.size = between(0.35f, 0.65f);
        spark.life = static_cast<int>(between(10, 22));
        spark.fades = 0.6f;
        spark.colour = kBlow;
        spark.last = {1.1f, 0.55f, 0.25f};
        add(spark);
    }
    return true;
}

// Two strokes of light cross it, and it goes up in a cloud that is a skull on crossed bones for a moment. Out of that comes what it has left
// behind.
bool Effects::watch_defeat(Sight& sight) {
    constexpr float kSizes[] = {0.68f, 0.82f, 1.0f, 1.35f}, kFar = 14, kTakes = 9;
    constexpr float kCrosses = 2, kBursts = 4, kSteps = 3.75f;  // pictures of the game's sprite, and how long each of them is
    constexpr int kStares = 8;                                   // steps
    constexpr Colour kSkull{0.58f, 0.70f, 1.25f};
    const float size = kSizes[std::clamp(static_cast<int>(read(sight, known_.size, 2)), 0, 3)], far = kFar * size;
    const Instance& self = *sight.instance;
    Particle middle = on(sight, self.x, self.y);
    middle.depth.row = 9;
    for (int stroke = 0; stroke < 2; stroke++) {
        const float age = (sight.picture - static_cast<float>(stroke) * kCrosses) * kSteps / kTakes;
        if (age < 0 || age > 1) continue;
        // It runs from one end to the other, and its beginning follows.
        const float side = stroke == 0 ? 1.0f : -1.0f, tip = std::min(age * 2.4f + 0.2f, 1.0f), tail = std::max(age * 1.5f - 0.5f, 0.0f);
        const auto point = [&](float part) {
            Particle place = middle;
            place.x += (part * 2 - 1) * far * side;
            place.z -= (part * 2 - 1) * far * kUpright;
            return place;
        };
        show_stroke(point(tail), point(tip), 3.0f * size, kStroke, 1 - age * age * age);
        if (sight.age == 0 || (stroke == 1 && sight.last_picture < kCrosses)) add_sparks(middle, 4, 1.5f * size, kBlow);
    }
    const bool bursts = sight.picture >= kBursts && (sight.age == 0 || sight.last_picture < kBursts);
    if (!bursts) return false;
    add_flash(middle, 21 * size, 12, kStroke, 0.18f);
    Particle skull = sign_of(Particle::kSkull, middle, 7.4f * size, kStares + 2, kSkull);
    skull.grows = 0.08f * size;
    skull.fades = 0.2f;
    add(skull, kTells);
    part_cloud(middle, 1.15f * size, kStares);
    add_motes(middle, static_cast<int>(4 * size), 10 * size, kStroke);
    add_lamp(middle, 54 * size, {0.13f, 0.18f, 0.34f}, 20, 0);
    return false;
}

// --- Out of the floor ------------------------------------------------------------------------------------------------

// What lives in the sand throws it up.
bool Effects::watch_digger(Sight& sight) {
    const int doing = read_whole(sight.instance->find(known_.state), 0);
    const Particle foot = at(sight, sight.instance->x + around(0, 5), sight.instance->y + between(-1, 3));
    const Colour crumbs = crumbs_of(foot);
    if (doing == kWakes || doing == kSleeps) {
        if (now(sight, 3)) add_chips(foot, 1, 0.55f, 1.7f, 0.9f, crumbs);
        if (now(sight, 4)) stir_up(foot, 2, 8, 2.0f, 0.42f);
    } else if (doing == kWalks && now(sight, 6)) {
        stir_up(foot, 1, 6, 1.9f, 0.40f);
        add_chips(foot, 1, 0.45f, 1.1f, 0.7f, crumbs);
    }
    return watch_enemy(sight);
}

// The slime squeezes through the cracks between the stones.
bool Effects::watch_slime(Sight& sight) {
    constexpr Colour kSlime{0.52f, 0.72f, 0.16f};
    const int doing = read_whole(sight.instance->find(known_.state), 0);
    if (doing == kWakes && now(sight, 8)) {
        Particle foot = at(sight, sight.instance->x + around(0, 4), sight.instance->y + between(-2, 2));
        stir_up(foot, 1, 5, 1.3f, 0.34f);
        add_chips(foot, 1, 0.4f, 1.2f, 0.7f, kSlime);
    }
    return watch_enemy(sight);
}

// The magician comes out of nothing, and becomes nothing again: small lights gather, and fly away.
bool Effects::watch_magician(Sight& sight) {
    constexpr Colour kWarm{1.25f, 0.70f, 0.28f}, kCold{0.45f, 0.70f, 1.25f};
    constexpr float kFar = 17, kTakes = 16;
    const int doing = read_whole(sight.instance->find(known_.state), 0), before = static_cast<int>(sight.held[0]);
    const Colour colour = read(sight, known_.type) > 0.5 ? kCold : kWarm;
    Particle middle = middle_of(sight);
    middle.depth.row = 3;
    if (doing == kWakes && now(sight, 2)) {
        Particle mote = middle;
        const float way = between(0, kRound);
        mote.x += std::cos(way) * kFar;
        mote.z += std::sin(way) * kFar * kUpright;
        mote.across = -std::cos(way) * kFar / kTakes;
        mote.up = -std::sin(way) * kFar / kTakes * kUpright;
        mote.light = Particle::kShines;
        mote.size = between(0.4f, 0.7f);
        mote.life = static_cast<int>(kTakes);
        mote.opens = 6;
        mote.fades = 0.15f;
        mote.colour = mote.last = colour;
        add(mote);
    }
    if (sight.age > 0 && doing == kShoots && before == kWakes) {
        add_glint(middle, 9, 12, colour);
        add_flash(middle, 15, 12, colour, 0.45f);
    }
    if (doing == kSleeps && now(sight, 3)) add_motes(middle, 1, 8, colour);
    // Nobody shall know from its shadow where it will come back.
    return watch_enemy(sight) && read(sight, known_.visible, 1) > 0.5;
}

}  // namespace beyond
