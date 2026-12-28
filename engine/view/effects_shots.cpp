// What flies through the room and hurts: the game's pictures stay, and light, fire and sparks show from where they come. What enemies shoot
// has to be seen first, so it glows.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr float kUpright = static_cast<float>(kSolidRise);
constexpr Colour kFire{1.00f, 0.50f, 0.12f}, kSpark{1.25f, 0.92f, 0.42f};
}  // namespace

// Fire that something in motion leaves behind.
void Effects::add_flame_behind(const Sight& sight, const Particle& from, float size, const Colour& colour) {
    Particle flame = from;
    flame.shape = Particle::kFire;
    flame.light = Particle::kBurns;
    flame.seed = static_cast<uint8_t>(between(0, 63));
    flame.depth.row = std::min(flame.depth.row, kBehind);
    flame.x += around(0, 1);
    flame.z += around(0, 1);
    flame.across = static_cast<float>(sight.x - sight.last_x) * 0.25f;
    flame.down = static_cast<float>(sight.y - sight.last_y) * 0.25f;
    flame.up = between(0.05f, 0.25f);
    flame.size = size * between(0.8f, 1.1f);
    flame.grows = -size * 0.035f;
    flame.life = static_cast<int>(between(11, 17));
    flame.fades = 0.3f;
    flame.colour = colour;
    flame.last = {colour.red * 0.6f, colour.green * 0.3f, colour.blue * 0.4f};
    add(flame, 0.9f);
}

// A shot has to be seen before its light is. So that is weak where it is: a floor as light as the shot would hide it. In a lit room it is stronger, and falls on what stands around it.

// A breath of light where a shot begins, so one sees who has fired it.
void Effects::leave_muzzle(const Sight& sight, const Particle& from, const Colour& colour) {
    if (sight.age > 0) return;
    Particle light = from;
    light.depth.row = kBehind - 6;  // add_flash puts it in front of its place
    add_flash(light, 13, 12, colour, 0.5f);
    add_sparks(from, 4, 1.0f, colour);
}

bool Effects::watch_fire_ball(Sight& sight) {
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = kBehind;
    leave_muzzle(sight, middle, kFire);
    show_light(middle, 15, kFire, 0.28f);
    light_shot(sight, middle, 62, kFire * 0.42f, 0);
    if (now(sight, 2)) add_flame_behind(sight, middle, 4.4f, kFire);
    if (now(sight, 5)) add_ember(middle, kFire, 0.5f);
    return true;
}

// A dart of fire, which is much faster.
bool Effects::watch_fire_dart(Sight& sight) {
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = kBehind;
    leave_muzzle(sight, middle, kFire);
    show_light(middle, 14, kFire, 0.26f);
    light_shot(sight, middle, 62, kFire * 0.42f);
    draw_trail(sight, middle, 2.6f, 13, {1.2f, 0.62f, 0.18f}, 0.75f);
    if (now(sight, 3)) add_flame_behind(sight, middle, 2.6f, kFire);
    if (now(sight, 2)) add_sparks(middle, 1, 0.7f, kSpark);
    return true;
}

bool Effects::watch_red_ball(Sight& sight) {
    constexpr Colour kRed{1.25f, 0.24f, 0.26f};
    Particle middle = on(sight, sight.instance->x + 0.5, sight.instance->y - 0.5);
    middle.depth.row = kBehind;
    leave_muzzle(sight, middle, kRed);
    show_light(middle, 11, kRed, 0.24f);
    light_shot(sight, middle, 56, kRed * 0.34f, 0);
    draw_trail(sight, middle, 3.0f, 16, kRed, 0.70f);
    if (now(sight, 5)) {
        Particle mote = middle;
        mote.x += around(0, 2);
        mote.z += around(0, 2);
        mote.light = Particle::kShines;
        mote.size = between(0.35f, 0.6f);
        mote.life = static_cast<int>(between(14, 26));
        mote.fades = 0.8f;
        mote.colour = {1.25f, 0.55f, 0.5f};
        mote.last = kRed;
        add(mote, 0.8f);
    }
    return true;
}

// The magician's half moon.
bool Effects::watch_half_moon(Sight& sight) {
    constexpr Colour kWarm{1.25f, 0.62f, 0.18f}, kCold{0.35f, 0.62f, 1.25f};
    const Colour colour = read(sight, known_.type) > 0.5 ? kCold : kWarm;
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = kBehind;
    leave_muzzle(sight, middle, colour);
    show_light(middle, 17, colour, 0.15f);
    light_shot(sight, middle, 60, colour * 0.34f);
    draw_trail(sight, middle, 7, 12, colour, 0.40f);
    if (now(sight, 3)) {
        Particle star = middle;
        const bool aside = std::fabs(sight.x - sight.last_x) > std::fabs(sight.y - sight.last_y);
        star.x += aside ? 0 : around(0, 7);
        star.z += aside ? around(0, 7) * kUpright : 0;
        add_glint(star, between(1.6f, 3.2f), static_cast<int>(between(8, 16)), colour);
    }
    return true;
}

// The player's arrow is only a line of light, and it splinters what it hits.
bool Effects::watch_arrow(Sight& sight) {
    constexpr float kStuck = 2;  // the picture in which it quivers
    const Instance& self = *sight.instance;
    const float turn = self.image_angle * 0.0174533f;
    constexpr float kTip = 3;
    Particle tip = on(sight, self.x - std::sin(turn) * kTip, self.y - std::cos(turn) * kTip);
    if (sight.picture < kStuck) {
        tip.depth.row = kBehind;
        draw_trail(sight, tip, 1.1f, 6, {0.80f, 0.90f, 1.15f}, 0.42f);
        return true;
    }
    if (sight.age > 0 && sight.last_picture < kStuck) {
        tip.depth.row = 5;
        add_sparks(tip, 6, 1.4f, kSpark);
        add_glint(tip, 4, 7, kSpark);
        add_chips(tip, 3, 0.8f, 1.2f, 0.9f, crumbs_of(tip));
        stir_up(tip, 3, 5, 1.3f, 0.34f);
    }
    sight.middle = tip;
    sight.held[0] = turn;
    return true;
}

// The game lets it stick for a second. Then it falls out of the wall in two halves.
void Effects::leave_arrow(const Trace& sight) {
    constexpr float kStuck = 2, kHalf = 3.3f;
    constexpr Colour kShaft{0.66f, 0.66f, 0.72f}, kFeather{0.62f, 0.14f, 0.13f};
    if (sight.picture < kStuck) return;
    for (const bool is_point : {true, false}) {
        Particle half = sight.middle;
        half.shape = Particle::kShard;
        half.seed = static_cast<uint8_t>(between(Particle::kSplinter, 63));
        half.size = kHalf;
        half.y += is_point ? 1.0f : 3.5f;
        half.across = around(0, 0.35f);
        half.down = is_point ? 0.15f : 0.45f;
        half.up = is_point ? 0.2f : 0.7f;
        half.weight = 0.16f;
        half.bounce = 0.3f;
        half.turn = between(0, 6.28f);
        half.spin = around(0, 0.2f);
        half.life = 200;
        half.shades = 0.35f;
        half.colour = half.last = is_point ? kShaft : kFeather;
        half.stays = static_cast<uint8_t>((is_point ? GroundMark::kPoint : GroundMark::kFeathers) + 1);
        add(half);
    }
}

// Fire that circles around a block, in the colours of its kinds.
bool Effects::watch_fire_bar(Sight& sight) {
    constexpr Colour kColours[] = {{1.0f, 0.50f, 0.12f}, {0.20f, 0.52f, 1.10f}, {1.05f, 0.22f, 0.14f}};
    const Colour& colour = kColours[std::clamp(static_cast<int>(read(sight, known_.type)), 0, 2)];
    const bool moves = std::fabs(sight.x - sight.last_x) + std::fabs(sight.y - sight.last_y) > 0.05;
    if (!moves) return true;
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    // One knows each ball by its face and its red edge. So its flames are behind the next one, too, and it glows only a little.
    middle.depth.row = kBehind - 14;
    middle.z += 2;
    show_light(middle, 14, colour, 0.12f);
    if (now(sight, 5, sight.id % 5)) add_flame_behind(sight, middle, 4.0f, colour);
    if (now(sight, 17, sight.id % 17)) add_ember(middle, colour, 0.5f);
    return true;
}

// A skull in a ring of red lights, which cannot be hurt.
bool Effects::watch_bubble(Sight& sight) {
    constexpr Colour kRed{1.20f, 0.22f, 0.22f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = kBehind;
    show_light(middle, 14, kRed, 0.17f);
    if (now(sight, 6)) {
        Particle mote = middle;
        mote.x += around(0, 6);
        mote.z += around(0, 6) * kUpright;
        mote.light = Particle::kShines;
        mote.up = 0.15f;
        mote.size = between(0.4f, 0.65f);
        mote.life = static_cast<int>(between(18, 34));
        mote.fades = 0.8f;
        mote.colour = mote.last = kRed;
        add(mote, 0.8f);
    }
    return watch_enemy(sight);
}

// A bomb that falls out of the air, and its spark.
bool Effects::watch_falling_bomb(Sight& sight) {
    Particle middle = on(sight, sight.instance->x, sight.instance->y - 2);
    middle.depth.row = 2;
    light_around(sight, middle, 36, kSpark * 0.20f);
    if (now(sight, 2)) add_sparks(middle, 1, 0.6f, kSpark);
    if (now(sight, 6)) add_smoke(middle, 1.3f, {0.45f, 0.42f, 0.44f}, 0.35f);
    return true;
}

// The statue's eye throws a ray, which is a chain of small pictures in the game. It leaves the eye high over the floor and comes down to
// where the player stands.
bool Effects::watch_statue(Sight& sight) {
    constexpr int kLong = 25;                                // links of the chain that are there at a time
    constexpr double kEye = 19, kChest = 6, kNearest = 24;  // pixels over the floor, and to the player
    constexpr Colour kRed{1.20f, 0.24f, 0.08f}, kHot{1.25f, 0.80f, 0.42f};
    const Value *const across = sight.instance->find(known_.ray_x), *const down = sight.instance->find(known_.ray_y);
    const int last = std::min(read_length(across), read_length(down)) - 1, first = std::max(last + 1 - kLong, 0);
    Instance* const link = world_.first(link_);
    if (link && last > first && read(sight, known_.shooting) > 0.5) {
        const double eye_x = read_number(read_item(across, 0), 0), eye_y = read_number(read_item(down, 0), 0);
        const double far = std::max(std::hypot(link->x - eye_x, link->y - kChest - eye_y), kNearest);
        const auto point = [&](int number) {
            const double x = read_number(read_item(across, number), 0), y = read_number(read_item(down, number), 0);
            const double high = kEye + (kChest - kEye) * std::min(std::hypot(x - eye_x, y - eye_y) / far, 1.0);
            return over(sight, x, y + high, high);
        };
        const Particle tail = point(first), head = point(last);
        const float flat = static_cast<float>(head.x - tail.x), high = static_cast<float>(head.y - tail.y) - static_cast<float>(head.z - tail.z) / kUpright;
        const float length = std::max(std::hypot(flat, high), 0.1f);
        // Its light in the air, and the chain
        Band& band = bands_.find(sight.id, sight.depth);
        band.colour = band.hot = kRed;
        band.life = 100;
        band.strength = 0.3f;
        band.nodes.clear();
        for (int number = first; number <= last; number += 4) {
            constexpr float kTip = 8, kWidest = 7;  // links, to a point, and pixels
            Particle one = point(std::min(number, last)), other = one;
            const float wide = kWidest * std::min(0.2f + static_cast<float>(last - number) / kTip, 1.0f);
            one.x -= high / length * wide;
            one.z -= flat / length * wide * kUpright;
            other.x += high / length * wide;
            other.z += flat / length * wide * kUpright;
            one.depth.row = 6;
            const float age = 22 * static_cast<float>(last - number) / static_cast<float>(kLong);
            if (number == first) band.begin(one, other);
            else band.go_on(one, other, 12, age);
        }
        for (int number = first; number <= last; number++) {
            constexpr float kLink = 2.7f;
            Particle link_of = sign_of(Particle::kOrb, point(number), kLink, 1, kRed);
            link_of.depth.row = 6;
            show(link_of);
        }
        Particle eye = point(0), tip = head;
        eye.depth.row = tip.depth.row = 7;
        show_light(eye, 9, kRed, 0.4f);
        show_light(tip, 10, kRed, 0.4f);
        light_shot(sight, tip, 54, kRed * 0.40f);
        add_sparks(tip, 1, 0.9f, kHot);
        tip.z = static_cast<float>(sight.z);
        show_pool(tip, 20, kRed, 0.16f);
    } else {
        // What is left of it goes out quickly. The game ends the chain some links before what it hits.
        constexpr float kGoes = 14;
        const Instance* const hit = world_.first(ray_hit_);
        Band& band = bands_.find(sight.id, sight.depth);
        for (Band::Node& node : band.nodes) node.age += kGoes * static_cast<float>(passed_);
        if (hit) reach(band, over(sight, hit->x, hit->y + kChest, kChest));
    }
    return watch_enemy(sight);
}

// Once, if it is not there yet.
void Effects::reach(Band& band, const Particle& place) {
    constexpr float kNear = 3, kFar = 40;
    if (band.nodes.empty()) return;
    const Band::Node last = band.nodes.back();
    const float middle_x = (last.x[0] + last.x[1]) / 2, middle_y = (last.y[0] + last.y[1]) / 2, middle_z = (last.z[0] + last.z[1]) / 2;
    const float far = std::hypot(place.x - middle_x, place.y - middle_y);
    if (far < kNear || far > kFar) return;
    Particle one = place, other = place;
    one.x += last.x[0] - middle_x;
    one.y += last.y[0] - middle_y;
    one.z += last.z[0] - middle_z;
    other.x += last.x[1] - middle_x;
    other.y += last.y[1] - middle_y;
    other.z += last.z[1] - middle_z;
    one.depth.row = 6;
    band.go_on(one, other, far, last.age);
}

bool Effects::watch_ray_hit(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr Colour kCrimson{1.25f, 0.30f, 0.38f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 7;
    add_burst(middle, 9.4f, 9, kCrimson);
    add_flash(middle, 15, 11, kCrimson, 0.24f);
    add_pool(middle, 24, 13, kCrimson, 0.12f);
    add_sparks(middle, 9, 1.9f, {1.25f, 0.62f, 0.50f});
    return false;
}

}  // namespace beyond
