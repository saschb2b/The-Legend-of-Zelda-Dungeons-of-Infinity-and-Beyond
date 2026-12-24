// Bombs, and everything that bursts, breaks or falls apart.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/plants.h"
#include "view/read.h"

namespace beyond {

namespace {
constexpr Colour kFireColour{1.00f, 0.52f, 0.12f}, kEmber{0.80f, 0.20f, 0.05f}, kSpark{1.25f, 0.95f, 0.42f}, kFlash{1.25f, 1.12f, 0.80f};
constexpr float kRound = 6.2832f;
constexpr Colour kSmoke{0.58f, 0.55f, 0.58f}, kLitSmoke{0.86f, 0.50f, 0.30f}, kStoneDust{0.72f, 0.66f, 0.60f}, kStone{0.50f, 0.47f, 0.44f}, kBone{0.90f, 0.87f, 0.78f};
}  // namespace

// The fuse spits sparks as soon as it burns.
bool Effects::watch_bomb(Sight& sight) {
    const bool burns = sight.instance->image_speed > 0;
    if (!burns) return true;
    for (int i = 0; i < passed_; i++) {
        Particle spark = on(sight, sight.instance->x + 4, sight.instance->y - 13);
        spark.depth.row = 2;
        add_sparks(spark, 1, 0.75f, kSpark);
        if (chance() < 0.18f) {
            Particle puff = spark;
            puff.shape = Particle::kPuff;
            puff.seed = static_cast<uint8_t>(between(0, 63));
            puff.up = 0.30f;
            puff.across = around(0, 0.08f);
            puff.size = 1.4f;
            puff.grows = 0.05f;
            puff.wind = 0.4f;
            puff.life = 26;
            puff.fades = 0.8f;
            puff.strength = 0.42f;
            puff.colour = puff.last = kSmoke;
            add(puff);
        }
    }
    if (now(sight, 3)) add_glint(on(sight, sight.instance->x + 4, sight.instance->y - 13), between(2.5f, 4), 4, kSpark);
    return true;
}

// `size` is 1 for a bomb, whose ring on the floor ends where it does harm.
void Effects::explode(const Sight& sight, double y, float size) {
    const Particle middle = at(sight, sight.instance->x, y, 6);
    blast_ = steps_;
    blast_depth_ = middle.depth;
    add_flash(middle, 25 * size, 6, kFlash, 0.8f);
    add_flash(middle, 50 * size, 24, {1.0f, 0.45f, 0.14f}, 0.32f);
    Particle floor = middle;
    floor.z -= 6;
    add_ring(floor, 32 * size, 15, {1.2f, 0.85f, 0.50f}, 0.85f);
    const int fires = many(17);
    for (int i = 0; i < fires; i++) {
        Particle fire = middle;
        fire.shape = Particle::kFire;
        fire.light = Particle::kBurns;
        fire.seed = static_cast<uint8_t>(between(0, 63));
        const float way = kRound * (static_cast<float>(i) + chance()) / static_cast<float>(fires), fast = (i % 3 ? between(1.4f, 2.6f) : between(0.2f, 1.3f)) * size;
        fire.across = std::cos(way) * fast;
        fire.down = std::sin(way) * fast * 0.75f;
        fire.up = between(0.2f, 1.7f) * size;
        fire.drag = 0.13f;
        fire.age = -static_cast<int>(between(0, 4));
        fire.size = between(5.0f, 8.5f) * size;
        fire.grows = 0.10f;
        fire.life = static_cast<int>(between(17, 30));
        fire.fades = 0.30f;
        fire.colour = kFireColour;
        fire.last = kEmber;
        add(fire);
    }
    const int smokes = many(11);
    for (int i = 0; i < smokes; i++) {
        Particle smoke = middle;
        smoke.shape = Particle::kPuff;
        smoke.seed = static_cast<uint8_t>(between(0, 63));
        const float way = kRound * (static_cast<float>(i) + chance()) / static_cast<float>(smokes), far = between(3, 15) * size;
        smoke.x += std::cos(way) * far;
        smoke.y += std::sin(way) * far * 0.7f;
        smoke.across = std::cos(way) * 0.16f;
        smoke.down = std::sin(way) * 0.08f;
        smoke.up = between(0.30f, 0.75f);
        smoke.drag = 0.012f;
        smoke.wind = 0.9f;
        smoke.age = -static_cast<int>(between(7, 18));
        smoke.size = between(5, 8) * size;
        smoke.grows = 0.055f;
        smoke.life = static_cast<int>(between(56, 96));
        smoke.opens = 8;
        smoke.fades = 0.75f;
        smoke.strength = 0.58f;
        smoke.colour = kLitSmoke;
        smoke.last = kSmoke * 0.80f;
        smoke.cools = 0.30f;
        add(smoke);
    }
    add_sparks(middle, static_cast<int>(18 * size), 2.9f * size, kSpark);
    add_dust(floor, 14, 27 * size, 3.2f * size, kStoneDust, 0.50f);
    add_chips(middle, 13, 1.7f * size, 3.6f, 2.0f, kStone);
    add_soot(floor, 18 * size, 560);
    // Dust trickles from the walls that are near.
    constexpr double kNear = 90;
    for (int i = many(16); i > 0; i--) {
        const double x = middle.x + around(0, 52), behind = wall_behind(x, floor.y, floor.depth.low, kNear);
        if (behind >= kNear) continue;
        Particle grain = floor;
        grain.x = static_cast<float>(x);
        grain.y -= static_cast<float>(behind - 4);
        grain.z += between(16, 30);
        grain.up = -0.1f;
        grain.weight = 0.035f;
        grain.drag = 0.03f;
        grain.across = around(0, 0.05f);
        grain.bounce = 0;
        grain.size = between(0.3f, 0.6f);
        grain.age = -static_cast<int>(6 + behind * 0.12 + between(0, 46));
        grain.life = static_cast<int>(between(46, 70));
        grain.colour = grain.last = kStoneDust * between(0.8f, 1.1f);
        add(grain);
    }
}

bool Effects::watch_explosion(Sight& sight) {
    if (sight.age == 0) explode(sight, sight.instance->y + 4, 1);
    return false;
}

bool Effects::watch_large_explosion(Sight& sight) {
    if (sight.age == 0) explode(sight, sight.instance->y + 4, 0.8f);
    return false;
}

bool Effects::watch_small_explosion(Sight& sight) {
    if (sight.age == 0) explode(sight, sight.instance->y + 4, 0.45f);
    return false;
}

// --- Hidden doors ----------------------------------------------------------------------------------------------------

void Effects::open_walls() {
    constexpr int64_t kSoon = 60;
    for (const Door& door : rooms_.doors()) {
        const auto found = std::find(hidden_.begin(), hidden_.end(), door.id);
        if (door.secret == (found != hidden_.end())) continue;
        if (door.secret) {
            hidden_.push_back(door.id);
        } else {
            hidden_.erase(found);
            if (blast_ > 0 && steps_ - blast_ < kSoon) crumble(door);
        }
    }
}

// The stones that closed it tumble into the room, and dust rolls after them.
void Effects::crumble(const Door& door) {
    constexpr double kLeft = 8, kWide = 16, kTop = 8, kDeep = 14;  // of the opening in its frame
    // What the walls of every floor are made of
    constexpr Colour kWalls[] = {{0.55f, 0.52f, 0.48f}, {0.56f, 0.46f, 0.25f}, {0.44f, 0.40f, 0.64f}, {0.44f, 0.44f, 0.52f}, {0.54f, 0.50f, 0.43f},
                                 {0.42f, 0.44f, 0.55f}, {0.60f, 0.55f, 0.45f}, {0.68f, 0.56f, 0.43f}, {0.45f, 0.49f, 0.38f}, {0.40f, 0.44f, 0.74f},
                                 {0.48f, 0.40f, 0.34f}, {0.52f, 0.47f, 0.42f}, {0.44f, 0.36f, 0.57f}, {0.52f, 0.42f, 0.57f}};
    WallFrame frame;
    if (!rooms_.find_frame(door, frame)) return;
    const Colour& wall = kWalls[std::clamp(rooms_.floor(), 0, static_cast<int>(std::size(kWalls)) - 1)];
    const WallFrame::Place out = frame.way(0, 0, 1), along = frame.way(1, 0, 0);
    // One that comes out of the opening with such a speed.
    const auto from_there = [&](float speed) {
        const WallFrame::Place place = frame.at(kLeft + kWide * static_cast<double>(chance()), kTop + kDeep * static_cast<double>(chance()), 2);
        const float forward = speed * between(0.15f, 1), aside = around(0, 0.45f) * speed;
        Particle one;
        one.depth = blast_depth_;
        one.x = static_cast<float>(place.x);
        one.y = static_cast<float>(place.y);
        one.z = static_cast<float>(place.z);
        one.across = static_cast<float>(out.x) * forward + static_cast<float>(along.x) * aside;
        one.down = static_cast<float>(out.y) * forward + static_cast<float>(along.y) * aside;
        one.age = -static_cast<int>(between(0, 7));
        return one;
    };
    for (int i = many(44); i > 0; i--) {
        Particle stone = from_there(1.7f);
        stone.size = i % 4 == 0 ? between(2.4f, 4.2f) : between(0.5f, 2.2f);
        stone.shape = stone.size > 0.6f ? Particle::kStone : Particle::kGrain;
        stone.seed = static_cast<uint8_t>(between(0, 63));
        stone.up = between(-0.2f, 1.9f);
        stone.weight = 0.19f;
        stone.bounce = 0.36f;
        stone.turn = between(0, kRound);
        stone.spin = around(0, 0.25f);
        stone.life = static_cast<int>(between(180, 420));
        stone.fades = 0.15f;
        stone.shades = 0.45f;
        stone.colour = stone.last = wall * between(0.7f, 1.2f);
        add(stone);
    }
    for (int i = many(16); i > 0; i--) {
        Particle puff = from_there(1.6f);
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.up = between(0, 0.35f);
        puff.drag = 0.055f;
        puff.wind = 0.5f;
        puff.size = between(3.5f, 6.0f);
        puff.grows = 0.05f;
        puff.life = static_cast<int>(between(45, 90));
        puff.opens = 4;
        puff.fades = 0.85f;
        puff.strength = 0.55f;
        puff.colour = puff.last = wall * 0.4f + kStoneDust * 0.65f;
        add(puff);
    }
}

// --- What breaks -----------------------------------------------------------------------------------------------------

bool Effects::watch_pot(Sight& sight) {
    // Of sPot: the clay one and the golden skull
    constexpr Colour kClay[] = {{0.60f, 0.40f, 0.27f}, {0.48f, 0.29f, 0.26f}, {0.54f, 0.35f, 0.27f}}, kLip{0.70f, 0.54f, 0.20f};
    constexpr Colour kSkull[] = {{0.66f, 0.50f, 0.19f}, {0.56f, 0.40f, 0.26f}, {0.70f, 0.58f, 0.32f}};
    if (sight.age > 0) return false;
    const double index = read(sight, known_.palette, 1);
    if (index < 1) {
        // A bone that hits something ends like a pot, too.
        add_chips(on(sight, sight.instance->x, sight.instance->y), 10, 1.1f, 1.8f, 1.5f, kBone);
        return false;
    }
    const Particle middle = on(sight, sight.instance->x, sight.instance->y);
    const Colour(&colours)[3] = index < 2 ? kClay : kSkull;
    add_shards(middle, 15, 8, colours);
    add_splinters(middle, 4, 8, kLip);
    add_dust(at(sight, sight.instance->x, sight.instance->y + 6), 6, 11, 2.2f, kStoneDust, 0.42f);
    return false;
}

// It falls apart into the leaves that it is made of (plants.h).
bool Effects::watch_bush(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr double kFoot = 14, kMiddle = 5;   // so far below this effect the bush stood, and its middle from there
    constexpr float kWide = 7, kLeaf = 2.6f;
    constexpr Colour kPetals[] = {{0.55f, 0.38f, 0.62f}, {0.62f, 0.66f, 0.94f}, {0.80f, 0.82f, 1.0f}, {0.84f, 0.70f, 0.18f}};
    const bool is_green = sight.instance->sprite != flowers_sprite_;
    Particle middle = at(sight, sight.instance->x, sight.instance->y + kFoot - kMiddle, kMiddle);
    middle.depth.level = middle.depth.low ? kLevelLower : kLevelUpper;
    const auto green = [](int tone) {
        const float* const part = kPlantPalette[kBushColours * kColoursOfPlant + tone];
        return Colour{part[0], part[1], part[2]};
    };
    for (int i = many(34); i > 0; i--) {
        const Colour colour = is_green ? i % 8 == 0 ? green(2) * 0.85f : green(i % 2) * between(0.9f, 1.3f) : kPetals[i % 9 == 0 ? 3 : i % 3];
        const float way = between(0, kRound), far = std::sqrt(chance()), fast = between(0.2f, 1.2f);
        Particle leaf = middle;
        leaf.x += std::cos(way) * far * kWide;
        leaf.y += std::sin(way) * far * kWide * 0.6f;
        leaf.z += around(1, 5);
        leaf.across = std::cos(way) * fast + around(0, 0.2f);
        leaf.down = std::sin(way) * fast * 0.7f;
        leaf.up = between(0.3f, 1.6f);
        add_leaf(leaf, kLeaf * (i % 3 ? between(0.85f, 1.15f) : between(0.35f, 0.6f)), colour, i % 11 == 0);
    }
    return false;
}

bool Effects::watch_broken_rock(Sight& sight) {
    if (sight.age > 0) return false;
    const Particle middle = at(sight, sight.instance->x, sight.instance->y, 5);
    add_chips(middle, 11, 1.2f, 2.2f, 2.2f, kStone);
    add_dust(middle, 5, 8, 2, kStoneDust, 0.45f);
    return false;
}

}  // namespace beyond
