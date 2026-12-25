// What the storm tears off the trees, and what is left of it on whoever comes in (effects.h). storm.h has its rain.
#include <algorithm>
#include <cmath>

#include "view/cover.h"
#include "view/effects.h"
#include "view/stage.h"
#include "view/wind.h"

namespace beyond {

namespace {
constexpr Colour kGreen{0.20f, 0.50f, 0.31f}, kOld{0.46f, 0.44f, 0.20f};
constexpr float kRound = 6.2832f, kToned = 0.6f;
}  // namespace

// Leaves and twigs fly with the gusts, near and far, and tumble. Where they land they stay for a while. Like the rain they do not stop when
// somebody talks.
void Effects::blow_leaves(float time) {
    for (int i = std::max(passed_, 1); i > 0; i--) {
        tear_off_leaf(time);
        leaves_.step({&ground, this}, {storm_.wind(), time});
    }
    shown_.insert(shown_.end(), leaves_.all().begin(), leaves_.all().end());
}

// Some come with the wind from beyond the picture, others from the crowns in it.
void Effects::tear_off_leaf(float time) {
    constexpr float kOften = 0.18f, kSeldom = 0.02f, kBeside = 12;
    const float x = static_cast<float>(camera_.x), y = static_cast<float>(camera_.north());
    const float wide = static_cast<float>(camera_.width()), high = static_cast<float>(camera_.south() - camera_.north());
    const bool from_crown = chance() < 0.45f;
    Particle leaf;
    leaf.shape = Particle::kLeaf;
    leaf.x = from_crown ? x + wide * between(0.2f, 1) : x + wide + kBeside;
    leaf.y = y + high * between(-0.05f, 1.1f);
    const float blow = Wind::gust(leaf.x, leaf.y, time);
    if (chance() * 10 > (kSeldom + kOften * blow * blow) * static_cast<float>(many(10))) return;
    leaf.z = between(20, 120);
    if (from_crown) {
        const Cover crown = cover_at(rooms_, leaf.x, leaf.y, camera_.eye());
        if (crown.on != Cover::kLeaves) return;
        leaf.y = crown.y + 4;
        leaf.z = crown.z;
    }
    leaf.size = between(2.0f, 3.4f);
    leaf.across = between(-1.6f, -0.6f);
    leaf.up = between(0.3f, 1.1f);
    leaf.weight = 0.026f;
    leaf.drag = 0.035f;
    leaf.wind = between(1.1f, 1.7f);
    leaf.sways = between(0.3f, 0.8f);
    leaf.flips = between(0.10f, 0.26f);
    leaf.spin = around(0, 0.11f);
    leaf.turn = between(0, kRound);
    leaf.bounce = 0;
    leaf.life = static_cast<int>(between(170, 300));
    leaf.opens = 6;
    leaf.fades = 0.25f;
    leaf.seed = static_cast<uint8_t>(chance() * 255);
    leaf.colour = leaf.last = (chance() < 0.85f ? kGreen : kOld) * between(0.8f, 1.15f);
    leaves_.add(leaf);
}

// One that comes in with the player. It turns over as long as it moves, and the closer it is to the floor the flatter it lies.
bool Effects::watch_leaf(Sight& sight) {
    constexpr float kHalfTurn = kRound / 2, kFlat = 6;
    const double foot = read(sight, known_.foot, sight.instance->y), high = read(sight, known_.height);
    Particle leaf = at(sight, sight.instance->x, foot, 1.5 + kSolidRise * high);
    if (sight.age == 0) {
        sight.held[0] = between(6, 63);
        sight.held[1] = between(3.0f, 3.8f);
        blow_in_rain(sight);
    }
    const float way = static_cast<float>(sight.instance->x + 0.7 * foot), seed = std::floor(sight.held[0]);
    const float over = way * 0.085f + seed, lies = std::round(over / kHalfTurn) * kHalfTurn;
    leaf.shape = Particle::kLeaf;
    leaf.seed = static_cast<uint8_t>(seed);
    leaf.size = sight.held[1];
    leaf.flips = lies + (over - lies) * std::min(static_cast<float>(high) / kFlat, 1.0f) - seed;
    leaf.turn = way * 0.06f + seed;
    Particle shade = leaf;
    shade.x += 0.5f + 0.25f * static_cast<float>(high);
    shade.y += 0.6f;
    shade.z = static_cast<float>(sight.z) + 0.2f;
    shade.strength = 0.34f;
    shade.colour = shade.last = {};
    show(shade);
    const Colour drawn = leaf.seed % 8 ? kGreen : kOld;
    leaf.colour = leaf.last = mix(drawn, as_there(leaf, drawn, Matter::kLeaves), kToned) * 0.7f;  // wet and dead, or one takes it for something to pick up
    show(leaf);
    return false;
}

// After the storm, or when he has waded, the player is still wet: he drips for a while, and his first steps leave the prints of his boots,
// which dry up.
void Effects::dry(const Instance* link, const std::vector<Stand>& stands, int facing) {
    constexpr float kDrips = 700, kPrints = 20;           // steps of the game until he has stopped, and so many of his own
    constexpr double kStride = 8, kFar = 30;
    if (storm_.falls()) {
        wet_ = {1, 1};
    } else if (player_.wades) {
        wet_.drips = std::max(wet_.drips, 0.35f);
        wet_.soles = 1;
    }
    if (storm_.falls() || wet_.drips <= 0 || passed_ == 0 || !link) return;
    const auto stand = std::find_if(stands.begin(), stands.end(), [&](const Stand& one) { return one.object == link->object; });
    if (stand == stands.end() || stand->touch.air > 0) return;
    Particle from;
    from.depth.low = stand->low;
    from.depth.tall = stand->tall;
    from.depth.level = static_cast<uint8_t>(stand->low ? kLevelLower : kLevelUpper);
    from.z = from.under = static_cast<float>(stand->spot.z);
    // Water on the floor makes it darker, but not where there is some. The particle itself is not to be seen.
    const auto add_spot = [&](double x, double y, float size, float dark, int life, int falls) {
        if (is_water(x, y)) return;
        Particle spot = from;
        spot.x = static_cast<float>(x);
        spot.y = static_cast<float>(y);
        spot.shape = Particle::kPool;
        spot.seed = static_cast<uint8_t>(between(1, 63));
        spot.colour = spot.last = {};
        spot.strength = 0.01f;
        spot.size = size;
        spot.shades = dark;
        spot.age = -falls;
        spot.life = life;
        spot.fades = 0.7f;
        add(spot, 0.4f);
    };
    const double x = stand->middle, y = stand->spot.y, across = x - wet_.x, down = y - wet_.y, far = std::hypot(across, down);
    if (far > kFar || stand->inside > 0) {
        wet_.x = x;
        wet_.y = y;
    } else if (far >= kStride) {
        // Beside his way, where he was half a step ago: the ball of the foot, and the heel behind it.
        constexpr double kBeside = 2.6, kBall = 1.3, kHeel = 1.7;
        constexpr int kDries = 540;
        const double ahead = across / far, along = down / far, foot = wet_.is_right ? -kBeside : kBeside;
        const double middle_x = x - across / 2 - along * foot, middle_y = y - down / 2 + ahead * foot;
        add_spot(middle_x + ahead * kBall, middle_y + along * kBall, 2.5f, 0.30f * wet_.soles, kDries, 0);
        add_spot(middle_x - ahead * kHeel, middle_y - along * kHeel, 1.8f, 0.26f * wet_.soles, kDries - 60, 0);
        wet_ = {wet_.drips, std::max(wet_.soles - 1 / kPrints, 0.0f), x, y, !wet_.is_right};
    }
    wet_.drips -= static_cast<float>(passed_) / kDrips;
    if (chance() > 0.12f * wet_.drips * static_cast<float>(passed_)) return;
    constexpr float kWeight = 0.10f;
    const float which = chance();
    const Storm::Tip tip = Storm::find_tip(facing, which, chance());
    const TiltedCamera::Above place = camera_.above(x + static_cast<double>(tip.aside), y + 1, stand->spot.z, static_cast<double>(tip.up));
    const float high = static_cast<float>(place.z - stand->spot.z);
    Particle drop = from;
    drop.shape = Particle::kStreak;
    drop.x = static_cast<float>(place.x);
    drop.y = static_cast<float>(y) + 1;
    drop.z = static_cast<float>(place.z);
    drop.weight = kWeight;
    drop.size = 0.4f;
    drop.life = static_cast<int>(std::sqrt(2 * high / kWeight));
    drop.fades = 0;
    drop.strength = 0.8f;
    drop.colour = drop.last = {0.80f, 0.94f, 1.16f};
    add(drop, 0.4f);
    // They all fall from three places on him, so where he stands still they must not make black dots.
    add_spot(around(drop.x, 2.2f), around(drop.y, 1.2f), between(0.7f, 1.2f), 0.12f, 260, drop.life);
}

}  // namespace beyond
