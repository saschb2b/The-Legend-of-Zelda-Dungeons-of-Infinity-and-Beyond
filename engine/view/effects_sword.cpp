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

// The light of each sword's blade.
constexpr Colour kBlades[] = {{1.05f, 1.00f, 0.72f}, {0.82f, 0.94f, 1.12f}, {0.46f, 0.74f, 1.25f},
                              {0.48f, 1.20f, 0.78f}, {1.25f, 0.56f, 0.20f}, {1.25f, 1.00f, 0.42f}};
constexpr Colour kSpark{1.25f, 0.95f, 0.45f}, kStarBlue{0.42f, 0.82f, 1.25f}, kSparkle{0.52f, 0.86f, 1.25f}, kStarGold{1.25f, 0.77f, 0.14f};
constexpr Colour kGrass{0.34f, 0.66f, 0.27f}, kGlowing{1.25f, 0.46f, 0.08f};
constexpr float kBlossom = 5.2f, kTilted = 1.4f, kPlump = 0.5f;  // a plump star stands a little askew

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
    // Behind him or before him, and before a table over which it goes.
    const float before = sword.depth > link.depth ? -8.0f : std::max(3.0f, static_cast<float>(sight.order - sight.row) + 1);
    // In Behind view ordinary swings, lay the light trail horizontally in 3D depth at waist height in front of Link using his actual attack facing
    // instead of standing it upright in the air. Spin, poke, and overhead/flat views stay unchanged.
    const bool flat_shoulder = camera_.is_around() && !spins && state == kSwings && facing >= 1 && facing <= 4;
    constexpr float kFacingAngle[5] = {0, -1.5708f, 1.5708f, 3.1416f, 0};
    constexpr float kWaist = 9.5f, kForward = 3.0f;
    const float flat_x = link.x + std::cos(kFacingAngle[facing]) * kForward, flat_y = link.y + std::sin(kFacingAngle[facing]) * kForward;
    const float band_far = flat_shoulder ? (is_long ? 22.0f : 19.0f) : far;
    const auto at_turn = [&](float where, float out) {
        Particle point = flat_shoulder ? at(sight, flat_x + std::cos(where) * out, flat_y + std::sin(where) * out, kWaist)
                                       : on(sight, middle_x + std::cos(where) * out, middle_y + std::sin(where) * out);
        point.depth.row = before;
        return point;
    };
    float &last_way = sight.held[0], &last_turn = sight.held[1];
    Band& band = find_band(sight);
    band.kind = Band::kBlade;
    band.colour = colour;
    band.hot = colour * 0.30f + Colour{0.85f, 0.85f, 0.85f};
    band.life = spins ? 9.0f : 12.0f;
    band.covers = spins ? 0.15f : 0.55f;  // a spin is known by its stars
    band.strength = spins ? 0.45f : 1.0f;
    const bool begins = sight.age == 0 || band.nodes.empty() || static_cast<float>(turn) < last_turn;
    const float inside = flat_shoulder ? 0.42f : 0.46f;
    if (begins) {
        band.begin(at_turn(way, band_far * inside), at_turn(way, band_far));
    } else {
        float by = way - last_way;
        by -= kRound * std::round(by / kRound);
        const int parts = std::max(static_cast<int>(std::ceil(std::fabs(by) / kFine)), 1);
        for (int i = 1; i <= parts && std::fabs(by) > 0.01f; i++) {
            const float part = static_cast<float>(i) / static_cast<float>(parts), where = last_way + by * part;
            band.go_on(at_turn(where, band_far * inside), at_turn(where, band_far), std::fabs(by) * band_far / static_cast<float>(parts), (1 - part) * static_cast<float>(passed_));
        }
        // It goes through the air at his knees. On the ground that is a little further to the south.
        constexpr float kSouth = 4;
        Stir cut;
        cut.kind = Stir::kCuts;
        cut.x = middle_x;
        cut.y = middle_y + kSouth;
        cut.near = spins ? 4.0f : 6.0f;
        cut.far = far + 4;
        cut.from = last_way;
        cut.to = last_way + by;
        cut.strength = spins ? 3.2f : 2.6f;
        if (std::fabs(by) > 0.01f) stirs_.push_back(cut);
        if (std::fabs(by) > 0.05f) {
            Happening& stroke = tell(Happening::kStroke, at_turn(way, band_far * 0.8f), band_far);
            stroke.across = -std::sin(way) * by * band_far / static_cast<float>(passed_);
            stroke.down = std::cos(way) * by * band_far / static_cast<float>(passed_);
        }
    }
    if (!spins && turn >= kStraight && (begins || last_turn < kStraight)) {
        // A wall answers by itself (watch_knock). Where it only looks like one the blade goes into it as into air.
        const int meets = static_cast<int>(read(sight, known_.blade_meets));
        Particle tip = flat_shoulder ? at_turn(way, band_far) : on(sight, tip_x, tip_y);
        tip.depth.row = before + 1;
        if (meets == kNoWall && put_at_wall(tip, tip_x, tip_y)) strike_sparks(tip);
        else if (meets == kNoWall || meets == kOnlyLooksSo) add_glint(tip, 4.6f, 8, colour);
    }
    if (spins && begins) {
        // The wind of a full turn.
        Particle floor = at(sight, link.x, link.y);
        add_ring(floor, far, 13, colour, 0.16f);
        stir_up(floor, 9, far - 2, 1.8f, 0.26f);
    }
    if (turn != static_cast<int>(last_turn)) cut_grass(sight, link, state);
    last_way = way;
    last_turn = static_cast<float>(turn);
}

// Moves the tip of a blade, which is given in the room and in the flat picture, before the wall that it is in. False if there is none, or nothing else that is hard.
bool Effects::put_at_wall(Particle& tip, float x, float y) const {
    constexpr float kFoot = 2, kMiddle = 16, kHighest = 46;
    const float floor = tip.depth.low ? kLowerFloor : 0;
    const auto high = [&](float at_x) { return static_cast<float>(rooms_.height_at(at_x, y, tip.depth.low)) - floor; };
    if (high(x) < kFoot) return false;
    // The upper edge of a wall hides what is behind it.
    tip.z = std::min(tip.z, floor + kHighest);
    const float inward = high(x - 4) < high(x + 4) ? -1.0f : high(x - 4) > high(x + 4) ? 1.0f : 0;
    for (float at_x = x; inward != 0 && high(at_x) > kMiddle; at_x += inward) tip.x += inward;
    return true;
}

void Effects::strike_sparks(const Particle& tip) {
    add_cross(tip, 4.8f, 6);
    add_cold_sparks(tip, 6, 3.2f);
    add_sparks(tip, 4, 1.5f, kSpark);
    add_flash(tip, 8, 7, kStarGold, 0.4f);
    add_lamp(tip, 40, kStarGold * 0.5f, 9, 0);
}

// What a wall answers to the blade (game/scripts/NovaKnock.gml): stone throws sparks, fewer if he only pushes against it. Out of a thin one with a room
// behind it some dust trickles, and nothing shines.
bool Effects::watch_knock(Sight& sight) {
    if (sight.age > 0) return false;
    const float x = static_cast<float>(sight.instance->x), y = static_cast<float>(sight.instance->y);
    Particle tip = on(sight, x, y);
    tip.depth.row = y < static_cast<float>(sight.foot) - 14 ? -7.0f : 6.0f;  // His head is before the upper wall
    if (read(sight, known_.hollow) < 0.5) {
        put_at_wall(tip, x, y);
        if (read(sight, known_.struck) > 0.5) {
            strike_sparks(tip);
        } else {
            add_cross(tip, 3.6f, 5);
            add_cold_sparks(tip, 3, 2.4f);
        }
        return false;
    }
    // On the wall, where the picture shows the tip. The lower wall is low, and there it falls from its edge.
    constexpr float kBefore = 1.5f, kAtSide = 14;
    Walls::Place foot;
    if (rooms_.find_foot(x, y, tip.depth.low, foot)) {
        const double floor = tip.depth.low ? kLowerFloor : 0, up = foot.y - y;
        if (up > std::fabs(foot.x - x)) {
            const TiltedCamera::Above there = camera_.above(foot.x, foot.y, floor, up);
            tip.x = static_cast<float>(there.x);
            tip.y = static_cast<float>(foot.y) + kBefore;
            tip.z = static_cast<float>(there.z);
        } else if (up < -std::fabs(foot.x - x)) {
            tip.y = static_cast<float>(foot.y) - kBefore;
            tip.z = static_cast<float>(floor + Walls::kLowRise);
        } else {
            tip.x = static_cast<float>(foot.x) + (foot.x > x ? kBefore : -kBefore);
            tip.z = static_cast<float>(floor) + kAtSide;
        }
    }
    const Colour dust = dust_of(tip);
    trickle(tip, 12, 3.5f, dust, 0.5f, kTells);
    for (int i = many(3); i > 0; i--) {
        Particle puff = tip;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.x += around(0, 2);
        puff.up = between(-0.35f, -0.1f);
        puff.drag = 0.03f;
        puff.size = between(1.5f, 2.6f);
        puff.grows = 0.04f;
        puff.age = -static_cast<int>(between(0, 6));
        puff.life = static_cast<int>(between(22, 32));
        puff.opens = 4;
        puff.fades = 0.85f;
        puff.strength = 0.42f;
        puff.colour = puff.last = dust;
        add(puff, kTells);
    }
    return false;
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
        add_leaf(bit, between(1.1f, 1.9f), as_there(bit, kGrass, Matter::kGrass));
    }
}

// --- Sparkles --------------------------------------------------------------------------------------------------------

// The sword is ready for a spin: light gathers at its tip, turns cold and bursts.
bool Effects::watch_spin_spark(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr int kPicture = 3;  // steps
    Particle tip = on(sight, sight.instance->x, sight.instance->y);
    tip.depth.row = 5;
    add_cross(tip, 6, kPicture + 1);
    add(sign_of(Particle::kOrb, tip, 7.4f, kPicture + 1, kGlowing, kPicture), kTells);
    add_burst(tip, 9.4f, kPicture + 2, kStarBlue, 0, 2 * kPicture);
    add_hoop(tip, 9, 3 * kPicture, kStarGold, 12, 3 * kPicture);
    add_flash(tip, 15, 5 * kPicture, kStarGold, 0.40f);
    add_pool(tip, 22, 5 * kPicture, kStarGold, 0.22f);
    return false;
}

// The small star that the game puts wherever something is magical, cold or healed.
bool Effects::watch_sparkle(Sight& sight) {
    if (follow_gleam(sight) || sight.age > 0) return false;
    Particle star = on(sight, sight.instance->x, sight.instance->y);
    star.depth.row = std::max(static_cast<float>(sight.order - sight.row) + 1, 14.0f);  // in front of whom it belongs to
    lift(sight, sight.instance->x, sight.instance->y, star, kIsFrozen);
    if (sight.rests) {
        // What is left of a piece of ice. There are many of them.
        for (int i = many(2); i > 0; i--) add_frost(star);
        return false;
    }
    star.up = 0.04f;
    add_star(star, 4.4f, 26, kSparkle);
    add_flash(star, 7, 16, kStarBlue, 0.16f);
    return false;
}

// The ones that a spin leaves along its way: first a white blossom with a golden rim, and soon only a thin cross.
bool Effects::watch_charge_spark(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr int kPicture = 5;  // steps
    Particle star = on(sight, sight.instance->x, sight.instance->y);
    star.depth.row = 5;
    Particle blossom = sign_of(Particle::kStar, star, kBlossom, kPicture + 1, kStarGold);
    blossom.torn = kPlump;
    blossom.turn = kTilted;
    blossom.fades = 0;
    add(blossom, kTells);
    add_star(star, 4.2f, 3 * kPicture, kStarGold, 0, kPicture);
    // There are many of them at once, and too much light would hide what they are.
    add_flash(star, 8, 12, kStarGold, 0.04f);
    add_pool(star, 14, 18, kStarGold, 0.07f);
    if (chance() < 0.5f) {
        star.light = Particle::kShines;
        star.up = -0.1f;
        add_mote(star, kStarGold);
    }
    return false;
}

// --- The beam --------------------------------------------------------------------------------------------------------

// Four stars that fly around a middle, each smaller than the one before it, now golden and now blue. The game says where each of them is. The same
// ones fly around the player and bring him back to life.
bool Effects::watch_sword_beam(Sight& sight) {
    constexpr Colour kBlue{0.50f, 0.82f, 1.25f};
    constexpr float kDegree = 0.0174533f, kFar = 16, kInside = 0.66f, kLong = 1.9f, kOld = 10;  // radians, and pixels
    constexpr float kSizes[] = {kBlossom, 4.0f, 2.9f, 1.5f};
    constexpr int kParts = 10;
    Instance& beam = *sight.instance;
    const Value *const across = beam.find(known_.beam_x), *const down = beam.find(known_.beam_y);
    const Colour colour = read(sight, known_.beam_colour) > 0.5 ? kBlue : kStarGold;
    const auto star_at = [&](int number) {
        Particle star = on(sight, read_number(read_item(across, number), beam.x), read_number(read_item(down, number), beam.y));
        star.depth.row = 3;
        return star;
    };
    if (sight.age > 0) {
        // The light that they leave in the air
        const float turn = static_cast<float>(read(sight, known_.beam_turn)) * kDegree, way = read(sight, known_.beam_way, 1) > 0 ? 1.0f : -1.0f;
        const auto at_turn = [&](float where, float out) { return on(sight, beam.x + std::cos(where) * out, beam.y - std::sin(where) * out); };
        Band& band = find_band(sight);
        band.kind = Band::kBlade;
        band.colour = band.hot = colour;
        band.life = kOld + 2;
        band.covers = 0.10f;
        band.strength = 0.34f;
        band.nodes.clear();
        for (int i = 0; i <= kParts; i++) {
            const float back = 1 - static_cast<float>(i) / static_cast<float>(kParts), where = turn - way * back * kLong;
            if (i == 0) band.begin(at_turn(where, kFar * kInside), at_turn(where, kFar));
            else band.go_on(at_turn(where, kFar * kInside), at_turn(where, kFar), kFar * kLong / static_cast<float>(kParts), back * kOld);
        }
    }
    for (int i = 0; i < static_cast<int>(std::size(kSizes)); i++) {
        Particle star = sign_of(Particle::kStar, star_at(i), kSizes[i], 1, colour);
        star.torn = i == 0 ? kPlump : 0.0f;
        star.turn = i == 0 ? kTilted : 0.0f;
        show(star);
    }
    if (now(sight, 3)) add_star(star_at(0), 2.2f, 12, colour);
    // The game has a lamp of its own on the floor below them.
    show_light(star_at(0), 10, colour, 0.15f);
    return false;
}

// Where it ends, and where a magician's ball does: a ball with teeth, out of which four bolts fly.
bool Effects::watch_beam_hit(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr Colour kBall{1.25f, 0.66f, 0.10f}, kBolt{1.25f, 0.78f, 0.17f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 6;
    add_burst(middle, 9.0f, 4, kBall);
    add_bolts(middle, 6, 19, 5.4f, 9, kBolt, 3);
    add_flash(middle, 18, 10, kStarGold, 0.10f);
    add_pool(middle, 32, 13, kStarGold, 0.08f);
    add_sparks(middle, 7, 2.2f, kSpark);
    return false;
}

// Metal on something hard: a cross that grows, and a ring that breaks.
bool Effects::watch_wall_hit(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr float kNear = 6;       // pixels
    constexpr int64_t kJustNow = 2;  // steps
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    // The game names the ground below whatever was thrown.
    if (thrown_at_ >= 0 && steps_ - thrown_at_ <= kJustNow && std::fabs(thrown_.x - middle.x) < kNear) middle = thrown_;
    middle.depth.row = 6;
    add_star(middle, 3, 3, kStarGold);
    add_cross(middle, 4.8f, 4, 2);
    add_cross(middle, 7.8f, 4, 5);
    add_hoop(middle, 8, 4, kStarGold, 0, 8);
    add_hoop(middle, 9, 4, kStarGold, 12, 11);
    add_flash(middle, 11, 9, kStarGold, 0.25f);
    add_cold_sparks(middle, 5, 3.4f);
    add_sparks(middle, 4, 1.7f, kSpark);
    return false;
}

}  // namespace beyond
