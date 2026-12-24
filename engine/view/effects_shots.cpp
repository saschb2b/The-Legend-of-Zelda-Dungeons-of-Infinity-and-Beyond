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
    flame.depth.row = -3;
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

bool Effects::watch_fire_ball(Sight& sight) {
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = -2;
    show_light(middle, 15, kFire, 0.45f);
    if (now(sight, 2)) add_flame_behind(sight, middle, 4.4f, kFire);
    if (now(sight, 5)) add_ember(middle, kFire, 0.5f);
    return true;
}

// A dart of fire, which is much faster.
bool Effects::watch_fire_dart(Sight& sight) {
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = -2;
    show_light(middle, 14, kFire, 0.40f);
    draw_trail(sight, middle, 2.6f, 13, {1.2f, 0.62f, 0.18f}, 0.75f);
    if (now(sight, 3)) add_flame_behind(sight, middle, 2.6f, kFire);
    if (now(sight, 2)) add_sparks(middle, 1, 0.7f, kSpark);
    return true;
}

bool Effects::watch_red_ball(Sight& sight) {
    constexpr Colour kRed{1.25f, 0.24f, 0.26f};
    Particle middle = on(sight, sight.instance->x + 0.5, sight.instance->y - 0.5);
    middle.depth.row = -2;
    show_light(middle, 11, kRed, 0.36f);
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
    middle.depth.row = -2;
    show_light(middle, 17, colour, 0.40f);
    draw_trail(sight, middle, 7, 12, colour, 0.50f);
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
        tip.depth.row = -2;
        draw_trail(sight, tip, 1.1f, 6, {0.80f, 0.90f, 1.15f}, 0.42f);
        return true;
    }
    if (sight.age > 0 && sight.last_picture < kStuck) {
        tip.depth.row = 5;
        add_sparks(tip, 6, 1.4f, kSpark);
        add_glint(tip, 4, 7, kSpark);
        add_chips(tip, 3, 0.8f, 1.2f, 0.9f, dust_of(tip));
        add_dust(tip, 3, 5, 1.3f, dust_of(tip), 0.34f);
    }
    return true;
}

// Fire that circles around a block, in the colours of its kinds.
bool Effects::watch_fire_bar(Sight& sight) {
    constexpr Colour kColours[] = {{1.0f, 0.50f, 0.12f}, {0.20f, 0.52f, 1.10f}, {1.05f, 0.22f, 0.14f}};
    const Colour& colour = kColours[std::clamp(static_cast<int>(read(sight, known_.type)), 0, 2)];
    const bool moves = std::fabs(sight.x - sight.last_x) + std::fabs(sight.y - sight.last_y) > 0.05;
    if (!moves) return true;
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = -2;
    show_light(middle, 14, colour, 0.30f);
    if (now(sight, 4, sight.id % 4)) add_flame_behind(sight, middle, 4.6f, colour);
    if (now(sight, 17, sight.id % 17)) add_ember(middle, colour, 0.5f);
    return true;
}

// A skull in a ring of red lights, which cannot be hurt.
bool Effects::watch_bubble(Sight& sight) {
    constexpr Colour kRed{1.20f, 0.22f, 0.22f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = -2;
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
    if (now(sight, 2)) add_sparks(middle, 1, 0.6f, kSpark);
    if (now(sight, 6)) add_smoke(middle, 1.3f, {0.45f, 0.42f, 0.44f}, 0.35f);
    return true;
}

// The statue's eye throws a ray, which is a chain of small pictures in the game. It leaves the eye high over the floor and comes down to
// where the player stands.
bool Effects::watch_statue(Sight& sight) {
    constexpr int kLong = 25;                                // links of the chain that are there at a time
    constexpr double kEye = 19, kChest = 6, kNearest = 24;  // pixels over the floor, and to the player
    constexpr Colour kRed{1.25f, 0.20f, 0.12f}, kHot{1.25f, 1.02f, 0.72f};
    const Value *const across = sight.instance->find(known_.ray_x), *const down = sight.instance->find(known_.ray_y);
    const int last = std::min(read_length(across), read_length(down)) - 1, first = std::max(last + 1 - kLong, 0);
    Instance* const link = world_.first(link_);
    if (link && last > first && read(sight, known_.shooting) > 0.5) {
        const double eye_x = read_number(read_item(across, 0), 0), eye_y = read_number(read_item(down, 0), 0);
        const double far = std::max(std::hypot(link->x - eye_x, link->y - kChest - eye_y), kNearest);
        const auto point = [&](int number) {
            const double x = read_number(read_item(across, number), 0), y = read_number(read_item(down, number), 0);
            const double high = kEye + (kChest - kEye) * std::min(std::hypot(x - eye_x, y - eye_y) / far, 1.0);
            return at(sight, x, y + high, high * kSolidRise);
        };
        const Particle tail = point(first), head = point(last);
        const float flat = static_cast<float>(head.x - tail.x), high = static_cast<float>(head.y - tail.y) - static_cast<float>(head.z - tail.z) / kUpright;
        const float length = std::max(std::hypot(flat, high), 0.1f);
        for (const bool is_glow : {true, false}) {
            Band& band = bands_.find(is_glow ? -sight.id : sight.id, sight.depth);
            const float wide = is_glow ? 7.5f : 3.0f;
            band.colour = kRed;
            band.hot = is_glow ? kRed : kHot;
            band.life = 100;
            band.strength = is_glow ? 0.5f : 1.0f;
            band.covers = is_glow ? 0.0f : 0.9f;
            band.nodes.clear();
            for (int number = first; number <= last; number += 4) {
                Particle one = point(std::min(number, last)), other = one;
                one.x -= high / length * wide;
                one.z -= flat / length * wide * kUpright;
                other.x += high / length * wide;
                other.z += flat / length * wide * kUpright;
                one.depth.row = 6;
                const float age = 22 * static_cast<float>(last - number) / static_cast<float>(kLong);
                if (number == first) band.begin(one, other);
                else band.go_on(one, other, 12, age);
            }
        }
        Particle eye = point(0), tip = head;
        eye.depth.row = tip.depth.row = 7;
        show_light(eye, 9, kRed, 0.6f);
        show_light(tip, 10, kRed, 0.7f);
        add_sparks(tip, 1, 0.9f, kHot);
        tip.z = static_cast<float>(sight.z);
        show_pool(tip, 20, kRed, 0.22f);
    } else {
        // What is left of it goes out quickly.
        constexpr float kGoes = 14;
        for (const int id : {sight.id, -sight.id}) {
            for (Band::Node& node : bands_.find(id, sight.depth).nodes) node.age += kGoes * static_cast<float>(passed_);
        }
    }
    return watch_enemy(sight);
}

bool Effects::watch_ray_hit(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr Colour kRed{1.25f, 0.36f, 0.24f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 7;
    add_flash(middle, 15, 10, kRed, 0.8f);
    add_glint(middle, 8, 10, kRed);
    add_sparks(middle, 12, 1.9f, {1.25f, 0.70f, 0.42f});
    return false;
}

}  // namespace beyond
