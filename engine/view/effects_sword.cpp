// The sword: its arc, what it meets, and its beam.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f;
constexpr int kSwings = 12, kSpins = 13;  // what the player does then
constexpr int kStarTurns = 21;
constexpr int kUp = 1;  // 2 is down, 3 left, 4 right

// The light of each sword's blade.
constexpr Colour kBlades[] = {{1.05f, 1.00f, 0.72f}, {0.82f, 0.94f, 1.12f}, {0.46f, 0.74f, 1.25f},
                              {0.48f, 1.20f, 0.78f}, {1.25f, 0.56f, 0.20f}, {1.25f, 1.00f, 0.42f}};
constexpr Colour kSpark{1.25f, 0.95f, 0.45f}, kStarBlue{0.62f, 0.86f, 1.25f}, kStarGold{1.25f, 1.02f, 0.48f};
constexpr Colour kGrass{0.34f, 0.66f, 0.27f}, kDust{0.74f, 0.70f, 0.64f};

// Where the tip is in the four pictures of a short and of a long sword, from the origin of the sprite.
constexpr float kShortTips[][2] = {{0, -13.5f}, {3.5f, -13.5f}, {6.5f, -10.5f}, {6.5f, -7.5f}};
constexpr float kLongTips[][2] = {{0.5f, -17}, {5.5f, -17}, {7.5f, -11.5f}, {7.5f, -7.5f}};
// The circle on which that of a short one moves: its middle, from the place of whoever swings it, and its size. In a spin it goes all
// around him, else it lies before him where he faces: up, down, left or right. The tip is never more than three pixels beside it.
struct Circle {
    float x, y, far;
};
constexpr Circle kCircles[5] = {{0, -6.5f, 21.5f}, {-1, -17, 17}, {1, -1, 17}, {-8, -5, 17}, {8, -5, 17}};
constexpr float kLonger = 2.5f;

}  // namespace

bool Effects::watch_sword(Sight& sight) {
    Instance* const link = world_.first(link_);
    if (!link) return true;
    const int state = read_whole(link->find(known_.state), 0);
    if (state != kSwings && state != kSpins && state != kStarTurns) return true;
    const int sword = static_cast<int>(std::find(swords_, swords_ + kSwords, sight.instance->sprite) - swords_);
    if (sword < kSwords) swing(sight, *link, state, kBlades[sword]);
    return true;
}

// The arc from where its tip was in the last picture to where it is now.
void Effects::swing(Sight& sight, Instance& link, int state, const Colour& colour) {
    constexpr int kFirstOfSpin = 3, kStraight = 5;  // pictures of the player
    constexpr float kFine = 0.12f;                  // radians
    const Instance& sword = *sight.instance;
    const int turn = static_cast<int>(link.image_index);
    if (passed_ == 0 || (state == kSpins && turn < kFirstOfSpin)) return;
    const bool is_long = sword.sprite != swords_[0] && sword.sprite != swords_[1] && sword.sprite != swords_[2], spins = state != kSwings;
    const int facing = std::clamp(read_whole(link.find(known_.facing), 0), 0, 4), picture = std::clamp(static_cast<int>(sword.image_index), 0, 3);
    const Circle& circle = kCircles[spins ? 0 : facing];
    const float middle_x = link.x + circle.x, middle_y = link.y + circle.y, far = circle.far + (is_long ? kLonger : 0);
    // The tip, as the game turns its picture
    const float across = (is_long ? kLongTips : kShortTips)[picture][0] * sword.image_xscale, down = (is_long ? kLongTips : kShortTips)[picture][1] * sword.image_yscale;
    const float angle = sword.image_angle * kRound / 360, cosine = std::cos(angle), sine = std::sin(angle);
    const float tip_x = sword.x + across * cosine + down * sine, tip_y = sword.y - across * sine + down * cosine;
    const float way = std::atan2(tip_y - middle_y, tip_x - middle_x);
    const auto at_turn = [&](float where, float out) {
        Particle point = on(sight, middle_x + std::cos(where) * out, middle_y + std::sin(where) * out);
        point.depth.row = sword.depth > link.depth ? -8.0f : 3.0f;  // behind him or before him
        return point;
    };
    float &last_way = sight.held[0], &last_turn = sight.held[1];
    Band& band = find_band(sight);
    band.kind = Band::kBlade;
    band.colour = colour;
    band.hot = colour * 0.30f + Colour{0.85f, 0.85f, 0.85f};
    band.life = spins ? 15.0f : 12.0f;
    band.covers = 0.55f;
    const bool begins = sight.age == 0 || band.nodes.empty() || static_cast<float>(turn) < last_turn;
    constexpr float kInside = 0.46f;
    if (begins) {
        band.begin(at_turn(way, far * kInside), at_turn(way, far));
    } else {
        float by = way - last_way;
        by -= kRound * std::round(by / kRound);
        const int parts = std::max(static_cast<int>(std::ceil(std::fabs(by) / kFine)), 1);
        for (int i = 1; i <= parts && std::fabs(by) > 0.01f; i++) {
            const float part = static_cast<float>(i) / static_cast<float>(parts), where = last_way + by * part;
            band.go_on(at_turn(where, far * kInside), at_turn(where, far), std::fabs(by) * far / static_cast<float>(parts), (1 - part) * static_cast<float>(passed_));
        }
    }
    if (!spins && turn >= kStraight && (begins || last_turn < kStraight)) {
        Particle tip = on(sight, tip_x, tip_y);
        tip.depth.row = facing == kUp ? -7.0f : 4.0f;
        if (!meet_wall(tip, tip_x, tip_y)) add_glint(tip, 4.6f, 8, colour);
    }
    if (spins && begins) {
        // The wind of a full turn.
        Particle floor = at(sight, link.x, link.y);
        add_ring(floor, far, 13, colour, 0.40f);
        add_dust(floor, 9, far - 2, 1.8f, kDust, 0.26f);
    }
    if (turn != static_cast<int>(last_turn)) cut_grass(sight, link, state);
    last_way = way;
    last_turn = static_cast<float>(turn);
}

// A blade that is held against a wall strikes sparks. The tip is given in the room and in the flat picture. False if there is no wall.
bool Effects::meet_wall(Particle tip, float x, float y) {
    constexpr float kFoot = 2, kMiddle = 16, kHighest = 46;
    const float floor = tip.depth.low ? kLowerFloor : 0;
    const auto high = [&](float at_x) { return static_cast<float>(rooms_.height_at(at_x, y, tip.depth.low)) - floor; };
    if (high(x) < kFoot) return false;
    // The upper edge of a wall hides what is behind it.
    tip.z = std::min(tip.z, floor + kHighest);
    const float inward = high(x - 4) < high(x + 4) ? -1.0f : high(x - 4) > high(x + 4) ? 1.0f : 0;
    for (float at_x = x; inward != 0 && high(at_x) > kMiddle; at_x += inward) tip.x += inward;
    add_sparks(tip, 9, 1.6f, kSpark);
    add_flash(tip, 7, 6, {1.2f, 0.8f, 0.4f}, 0.7f);
    add_glint(tip, 3.4f, 7, kSpark);
    add_lamp(tip, 40, {0.75f, 0.55f, 0.30f}, 9, 0);
    return true;
}

// Over grass a few blades of it fly.
void Effects::cut_grass(const Sight& sight, Instance& link, int state) {
    constexpr float kFar = 15;
    const int facing = std::clamp(read_whole(link.find(known_.facing), 0), 0, 4);
    constexpr float kWays[5] = {0, -1.5708f, 1.5708f, 3.1416f, 0};
    const float middle = state == kSwings ? kWays[facing] + around(0, 1.1f) : between(0, kRound);
    Particle blade = at(sight, link.x + std::cos(middle) * kFar, link.y + std::sin(middle) * kFar);
    if (rooms_.matter_at(blade.x, blade.y, blade.depth.low) != Matter::kGrass) return;
    for (int i = many(2); i > 0; i--) {
        Particle bit = blade;
        bit.x += around(0, 5);
        bit.y += around(0, 5);
        bit.across = std::cos(middle) * 0.40f + around(0, 0.45f);
        bit.down = std::sin(middle) * 0.40f + around(0, 0.35f);
        bit.up = between(0.8f, 1.7f);
        add_leaf(bit, between(1.1f, 1.9f), kGrass);
    }
}

// --- Sparkles --------------------------------------------------------------------------------------------------------

bool Effects::watch_spin_spark(Sight& sight) {
    if (sight.age > 0) return false;
    Particle star = on(sight, sight.instance->x, sight.instance->y);
    star.depth.row = 4;
    add_glint(star, 9, 14, kStarGold);
    add_flash(star, 10, 10, kStarGold, 0.5f);
    return false;
}

// The small star that the game puts wherever something is magical, cold or healed.
bool Effects::watch_sparkle(Sight& sight) {
    if (sight.age > 0) return false;
    Particle star = on(sight, sight.instance->x, sight.instance->y);
    star.depth.row = 4;
    if (sight.rests) {
        // What is left of a piece of ice. There are many of them.
        for (int i = many(2); i > 0; i--) add_frost(star);
        return false;
    }
    star.up = 0.05f;
    add_glint(star, between(2.6f, 4.8f), static_cast<int>(between(14, 24)), kStarBlue);
    add_flash(star, 5, 14, kStarBlue, 0.16f);
    return false;
}

// Along the way of a spin, and once when the sword is ready for it.
bool Effects::watch_charge_spark(Sight& sight) {
    if (sight.age > 0) return false;
    Instance* const link = world_.first(link_);
    const bool spins = link && read_whole(link->find(known_.state), 0) == kSpins;
    Particle star = on(sight, sight.instance->x, sight.instance->y);
    star.depth.row = 5;
    if (spins) {
        star.x += around(0, 1.5f);
        star.z += around(0, 1.5f);
        add_glint(star, between(1.6f, 4.6f), static_cast<int>(between(8, 20)), kStarGold);
        add_sparks(star, 1, 0.7f, kStarGold);
        return false;
    }
    add_glint(star, 6, 18, kStarGold);
    add_flash(star, 9, 14, kStarGold, 0.32f);
    add_sparks(star, 5, 0.8f, kStarGold);
    return false;
}

// --- The beam --------------------------------------------------------------------------------------------------------

// In the game these are four stars that fly around each other. Here it is the blade's light, which goes on turning, with a star at its tip.
bool Effects::watch_sword_beam(Sight& sight) {
    constexpr Colour kGold{1.20f, 0.90f, 0.36f}, kBlue{0.44f, 0.76f, 1.20f};
    constexpr float kFar = 15, kInside = 0.42f, kFast = 0.34f, kLong = 3.6f, kOld = 10;  // pixels, and radians
    constexpr int kParts = 18;
    const Instance& beam = *sight.instance;
    const float part = 0.5f + 0.5f * std::sin(static_cast<float>(sight.age) * 0.30f), turn = static_cast<float>(sight.age) * kFast;
    const Colour colour = kGold * (1 - part) + kBlue * part;
    const auto at_turn = [&](float where, float out) { return on(sight, beam.x + std::cos(where) * out, beam.y + std::sin(where) * out); };
    Band& band = find_band(sight);
    band.kind = Band::kBlade;
    band.colour = colour;
    band.hot = colour * 0.45f + Colour{0.62f, 0.62f, 0.62f};
    band.life = kOld + 2;
    band.covers = 0.35f;
    band.nodes.clear();
    for (int i = 0; i <= kParts; i++) {
        const float back = 1 - static_cast<float>(i) / static_cast<float>(kParts), where = turn - back * kLong;
        if (i == 0) band.begin(at_turn(where, kFar * kInside), at_turn(where, kFar));
        else band.go_on(at_turn(where, kFar * kInside), at_turn(where, kFar), kFar * kLong / static_cast<float>(kParts), back * kOld);
    }
    Particle star = at_turn(turn, kFar * 0.92f);
    star.shape = Particle::kGlint;
    star.light = Particle::kShines;
    star.size = 5;
    star.colour = star.last = colour;
    star.depth.row = 3;
    show(star);
    if (now(sight, 2)) {
        star.shape = Particle::kGrain;
        star.size = between(0.35f, 0.6f);
        star.across = around(0, 0.25f);
        star.up = around(0, 0.25f);
        star.life = static_cast<int>(between(10, 24));
        star.fades = 0.8f;
        add(star, 0.8f);
    }
    show_pool(on(sight, beam.x, beam.y), 24, colour, 0.12f);
    return false;
}

// Where it ends, and where a magician's ball does.
bool Effects::watch_beam_hit(Sight& sight) {
    if (sight.age > 0) return false;
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 6;
    add_flash(middle, 17, 9, {1.15f, 0.80f, 0.38f}, 0.60f);
    add_glint(middle, 9, 11, kStarGold);
    add_sparks(middle, 14, 2.6f, kSpark);
    Particle floor = middle;
    floor.z = static_cast<float>(sight.z);
    add_ring(floor, 19, 12, {1.1f, 0.75f, 0.35f}, 0.50f);
    return false;
}

// Metal on something hard.
bool Effects::watch_wall_hit(Sight& sight) {
    if (sight.age > 0) return false;
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 6;
    add_glint(middle, 8, 8, kSpark);
    add_flash(middle, 9, 6, {1.2f, 0.75f, 0.35f}, 0.75f);
    add_sparks(middle, 9, 1.7f, kSpark);
    add_lamp(middle, 44, {0.70f, 0.50f, 0.28f}, 9, 0);
    return false;
}

}  // namespace beyond
