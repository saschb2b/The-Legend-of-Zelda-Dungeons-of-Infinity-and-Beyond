// Walls that are blown open, and what else gives way there: curtains, blocks with a lock, plates in the floor.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/effects.h"
#include "view/wall_pictures.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr Colour kDust{0.70f, 0.65f, 0.61f}, kLitDust{1.02f, 0.72f, 0.46f}, kMote{0.80f, 0.50f, 0.22f};
constexpr Colour kRampart{0.54f, 0.50f, 0.39f};  // the middle of the tones of the castle's outer wall (rampart_stones.cpp)
constexpr float kMiddle = 16, kFoot = 24;  // of the picture of the castle's wall door
constexpr float kHigh = 17;                // how high its opening is there

// The shader gives twigs a brown of their own. A thread keeps the colour of what it was a part of.
Colour as_thread(const Colour& colour) { return {colour.red / 0.62f, colour.green / 0.40f, colour.blue / 0.30f}; }
}  // namespace

// A few grains that run down a wall from a place before it. `lasts`: 1 is slow, half of it only half a second.
void Effects::trickle(const Particle& from, int count, float far, const Colour& colour, float lasts, float matters) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        Particle grain = from;
        grain.x += around(0, far);
        grain.weight = 0.045f;
        grain.drag = 0.02f;
        grain.across = around(0, 0.06f);
        grain.bounce = 0;
        grain.size = between(0.3f, 0.6f);
        grain.age = -static_cast<int>(between(0, 26) * lasts);
        grain.life = static_cast<int>(between(40, 70) * lasts);
        grain.colour = grain.last = colour * between(0.7f, 1.1f);
        add(grain, matters);
    }
}

// The castle's outer wall, where somebody can blow himself a way in. Before that dust trickles from the crack now and then. When it opens,
// stones tumble out onto the grass and stay there, dust rolls after them in the light from inside, and a few more stones come later.
bool Effects::watch_wall_door(Sight& sight) {
    const double x = sight.instance->x + kMiddle, foot = sight.instance->y + kFoot;
    float& since = sight.held[0];  // it was opened. 0 before
    const auto dust_from = [&](double from, double y, int count, float far) {
        Particle place = on_front(sight, from, y);
        place.y += 1.5f;
        trickle(place, count, far, kRampart * 1.15f);
    };
    // The view has its hole in the step in which that is so. The game's picture follows in the next one.
    if (sight.picture < 1 && read(sight, known_.opened) < 0.5) {
        since = 0;
        if (now(sight, 150, 40)) dust_from(x - 3, foot - 9, 7, 4);
        return true;
    }
    const auto throw_stone = [&](double from, double up, float speed, bool is_block = false) {
        Particle stone = on_front(sight, from, foot - up);
        stone.y += 1.5f;
        const bool is_large = is_block || chance() < 0.4f;
        stone.size = is_block ? between(4.0f, 5.4f) : is_large ? between(1.6f, 3.4f) : between(0.4f, 1.3f);
        stone.shape = stone.size > 0.6f ? Particle::kStone : Particle::kGrain;
        stone.seed = static_cast<uint8_t>(is_block ? between(Particle::kBlock, 63) : between(0, Particle::kBlock));
        stone.shades = is_large ? 0.4f : 0;
        stone.colour = stone.last = kRampart * between(0.65f, 1.15f);
        stone.across = around(static_cast<float>(from - x) * 0.07f, 0.55f) * speed;
        stone.down = between(0.25f, 2.0f) * speed;
        stone.up = between(-0.2f, 2.1f) * speed;
        stone.weight = 0.19f;
        stone.drag = 0.006f;
        stone.bounce = 0.36f;
        stone.turn = between(0, 6.2832f);
        stone.spin = around(0, is_block ? 0.10f : 0.3f);
        stone.life = static_cast<int>(between(800, 1300));
        stone.fades = 0.12f;
        add(stone);
    };
    const auto roll_dust = [&](int count, float size, float speed) {
        for (int i = many(static_cast<float>(count)); i > 0; i--) {
            Particle puff = on_front(sight, x + around(0, 8), foot - between(1, kHigh * 0.7f));
            puff.shape = Particle::kPuff;
            puff.seed = static_cast<uint8_t>(between(0, 63));
            puff.y += 2;
            puff.across = around(0, 0.75f) * speed;
            puff.down = between(0.4f, 2.0f) * speed;
            puff.up = between(0, 0.35f) * speed;
            puff.drag = 0.055f;
            puff.wind = 0.5f;
            puff.age = i % 3 == 0 ? 0 : -static_cast<int>(between(0, 12));
            puff.size = size * between(0.7f, 1.2f);
            puff.grows = 0.05f * speed;
            puff.life = static_cast<int>(between(60, 118));
            puff.opens = 4;
            puff.fades = 0.85f;
            puff.strength = 0.55f;
            puff.colour = kLitDust;
            puff.last = kDust * 0.8f;
            puff.cools = 0.6f;
            add(puff);
        }
    };
    const bool opens = since == 0;
    if (opens && sight.last_picture >= 1) since = 1000;  // that was before he came here
    const float before = since;
    since += static_cast<float>(opens ? 1 : passed_);
    const auto reaches = [&](float step) { return before < step && since >= step; };
    if (opens && before == 0) {
        // It breaks along its joints.
        for (int i = many(6); i > 0; i--) throw_stone(x + around(0, 7), between(4, kHigh), 0.8f, true);
        for (int i = many(34); i > 0; i--) throw_stone(x + around(0, 9), between(2, kHigh), 1);
        roll_dust(15, 5.5f, 1);
        dust_from(x, foot - kHigh, 22, 11);
    }
    // The edge is loose for a while.
    if (reaches(34) || reaches(58) || reaches(103)) {
        const double from = x + around(0, 9);
        for (int i = 0; i < 2; i++) throw_stone(from, kHigh, 0.35f);
        dust_from(from, foot - kHigh, 9, 3);
        roll_dust(2, 2.6f, 0.4f);
    }
    // What floats in the light that falls out.
    if (now(sight, 7)) {
        Particle mote = on_front(sight, x + around(0, 11), foot);
        mote.light = Particle::kShines;
        mote.y += between(3, 42);
        mote.z += between(2, 24);
        mote.across = around(0, 0.07f);
        mote.down = around(0.02f, 0.07f);
        mote.up = between(-0.03f, 0.05f);
        mote.wind = 0.06f;
        mote.size = between(0.28f, 0.5f);
        mote.life = static_cast<int>(between(80, 150));
        mote.opens = 24;
        mote.fades = 0.5f;
        mote.blinks = 0.3f;
        mote.colour = mote.last = kMote * between(0.6f, 1.1f);
        add(mote, 0.3f);
    }
    return true;
}

// The leaves that the storm blows into the castle behind the hero bring some of the rain with them.
void Effects::blow_in_rain(const Sight& sight) {
    for (int i = many(5); i > 0; i--) {
        Particle drop = at(sight, sight.instance->x + around(0, 5), sight.instance->y - between(2, 14), between(3, 15));
        drop.shape = Particle::kStreak;
        drop.across = around(0, 0.9f);
        drop.down = -between(1.2f, 4.2f);
        drop.up = between(-0.2f, 1.1f);
        drop.weight = 0.09f;
        drop.drag = 0.02f;
        drop.size = between(0.28f, 0.5f);
        drop.age = -static_cast<int>(between(0, 16));
        drop.life = static_cast<int>(between(18, 34));
        drop.fades = 0.5f;
        drop.strength = 0.75f;
        drop.colour = drop.last = Colour{0.78f, 0.92f, 1.15f} * between(0.7f, 1.1f);
        add(drop, 0.4f);
    }
}

// Cloth or roots before an opening, which a sword cuts through. The dust of years falls out of them.
bool Effects::watch_curtain(Sight& sight) {
    constexpr Colour kStuffs[] = {{0.20f, 0.42f, 0.70f}, {0.26f, 0.50f, 0.34f}, {0.52f, 0.29f, 0.27f}, {0.50f, 0.50f, 0.66f}};
    constexpr int kOfCloth = 2;  // of these. The others are roots
    constexpr double kWide = 32;
    constexpr float kUpper = 9, kLower = 30;  // rows of its picture
    float& was_open = sight.held[0];
    const float is_open = read(sight, known_.revealed) > 0.5 ? 1.0f : 0.0f;
    const bool opens = sight.age > 0 && is_open > was_open;
    was_open = is_open;
    if (!opens) return true;
    const std::string_view name = world_.game.sprites[static_cast<size_t>(sight.instance->sprite)].name;
    const WallPicture* const picture = std::find_if(std::begin(kWallPictureTable), std::end(kWallPictureTable), [&](const WallPicture& one) { return name == one.sprite; });
    WallFrame frame;
    if (picture == std::end(kWallPictureTable) || !rooms_.find_hung(*picture, sight.instance->x, sight.instance->y, frame)) return true;
    const WallFrame::Place out = frame.way(0, 0, 1);
    const auto from_there = [&](float down) {
        const WallFrame::Place there = frame.at(kWide * static_cast<double>(between(0.12f, 0.88f)), static_cast<double>(down), 2);
        Particle one = at(sight, sight.instance->x, sight.instance->y);
        const float fast = between(0.1f, 0.7f);
        one.x = static_cast<float>(there.x);
        one.y = static_cast<float>(there.y);
        one.z = static_cast<float>(there.z);
        one.across = static_cast<float>(out.x) * fast + around(0, 0.25f);
        one.down = static_cast<float>(out.y) * fast + around(0, 0.2f);
        return one;
    };
    const int kind = std::clamp(static_cast<int>(sight.picture), 0, static_cast<int>(std::size(kStuffs)) - 1);
    const bool is_cloth = kind < kOfCloth;
    const Particle foot = from_there(kLower);
    const Colour stuff = as_there(foot, kStuffs[kind], is_cloth ? Matter::kCloth : Matter::kWood), dust = dust_of(foot);
    const Colour crumbs = is_cloth ? dust * 0.55f : as_there(foot, {0.36f, 0.28f, 0.20f}, Matter::kEarth);
    for (int i = many(is_cloth ? 8 : 15); i > 0; i--) {
        Particle thread = from_there(between(kUpper, kLower));
        thread.up = between(0.1f, 0.9f);
        add_leaf(thread, is_cloth ? between(0.8f, 1.4f) : between(1.3f, 2.7f), as_thread(stuff) * between(0.55f, 0.95f), Leaf::kTwig);
    }
    for (int i = many(is_cloth ? 11 : 7); i > 0; i--) {
        Particle puff = from_there(between(kUpper, kLower));
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.up = between(-0.1f, 0.15f);
        puff.drag = 0.04f;
        puff.wind = 0.5f;
        puff.age = -static_cast<int>(between(0, 8));
        puff.size = between(2.4f, 4.4f);
        puff.grows = 0.045f;
        puff.life = static_cast<int>(between(38, 74));
        puff.opens = 5;
        puff.fades = 0.85f;
        puff.strength = 0.34f;
        puff.colour = puff.last = dust;
        add(puff);
    }
    // What falls reaches the floor a moment later (wall_roots.h).
    for (int i = many(is_cloth ? 4 : 10); i > 0; i--) {
        Particle puff = from_there(kLower);
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.across = puff.across * 1.4f + around(0, 0.3f);
        puff.down *= 1.4f;
        puff.up = between(0.02f, 0.12f);
        puff.drag = 0.07f;
        puff.wind = 0.3f;
        puff.age = -static_cast<int>(between(5, 9));
        puff.size = between(1.8f, 3.4f);
        puff.grows = 0.04f;
        puff.life = static_cast<int>(between(30, 58));
        puff.opens = 3;
        puff.fades = 0.85f;
        puff.strength = 0.36f;
        puff.colour = puff.last = dust;
        add(puff);
    }
    for (int i = many(18); i > 0; i--) {
        Particle grain = from_there(kUpper);
        grain.across *= 0.4f;
        grain.down *= 0.4f;
        grain.weight = 0.06f;
        grain.drag = 0.02f;
        grain.size = between(0.3f, 0.6f);
        grain.age = -static_cast<int>(between(0, 24));
        grain.life = static_cast<int>(between(40, 70));
        grain.colour = grain.last = crumbs * between(0.7f, 1.1f);
        add(grain, 0.5f);
    }
    return true;
}

// A block with a lock. It glints when the key turns, and a moment later only its dust is there.
bool Effects::watch_key_block(Sight& sight) {
    constexpr Colour kGold{1.25f, 0.98f, 0.45f};
    constexpr double kHalf = 8;
    float& was_open = sight.held[0];
    const float is_open = read(sight, known_.unlocked) > 0.5 ? 1.0f : 0.0f;
    if (is_open > was_open) {
        Particle lock = at(sight, sight.instance->x + kHalf, sight.instance->y + 2 * kHalf, kHalf);
        lock.depth.row = 6;
        add_glint(lock, 7, 11, kGold);
        add_sparks(lock, 6, 1.1f, kGold);
    }
    was_open = is_open;
    return true;
}

void Effects::leave_key_block(const Trace& sight) {
    if (sight.held[0] <= 0) return;  // the room was left
    constexpr float kHalf = 8;
    constexpr Colour kStone{0.50f, 0.51f, 0.55f};  // it has the same colour in every area
    Particle middle;
    middle.depth = sight.depth;
    middle.x = static_cast<float>(sight.x) + kHalf;
    middle.y = static_cast<float>(sight.y) + kHalf;
    middle.z = static_cast<float>(sight.z);
    stir_up(middle, 10, 18, 2.6f, 0.55f);
    add_chips(middle, 10, 1.2f, 1.7f, 1.6f, kStone);
    middle.z += 7;
    add_cloud(middle, 12, 13, kStone * 1.75f, kStone * 1.2f, 0.7f);  // as large as the block that was there
}

// A plate that sinks into the floor under somebody's weight. The air below it blows the dust out of the joint.
bool Effects::watch_floor_switch(Sight& sight) {
    constexpr float kHalf = 8;
    if (sight.age > 0 && sight.picture >= 1 && sight.last_picture < 1) {
        const Particle middle = at(sight, sight.instance->x + kHalf, sight.instance->y + kHalf);
        blow_out(middle, kHalf, kHalf * 0.8f, 14, 9, 1.9f, 0.50f);
    }
    return true;
}

// Low walls that a switch moves. When they are in the floor the last of them strikes the ground of its slot and blows the dust out of it, on all sides. Those
// that come up only shed a little.
bool Effects::watch_low_walls(Sight& sight) {
    constexpr float kEach = 9, kMost = 34, kRight = 0, kNear = 1.5708f;  // pixels of the edge for each cloud, and the ways out of it
    const float now = static_cast<float>(low_walls_.picture(*sight.instance)), before = sight.age > 0 ? sight.held[0] : now;
    sight.held[0] = now;
    const bool lands = now < 1 && before >= 1, comes = now >= 1 && before < 1;
    if (!lands && !comes) return true;
    std::vector<Rectangle> parts;
    float all = 0;
    low_walls_.each(*sight.instance, [&](double x, double y, double wide, double deep) {
        parts.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + wide), static_cast<float>(y + deep)});
        all += static_cast<float>(2 * (wide + deep));
    });
    for (int i = many(std::min(all / kEach, kMost) * (lands ? 1 : 0.4f)); i > 0; i--) {
        float at_edge = all * chance();
        for (const Rectangle& part : parts) {
            const float wide = part.right - part.left, deep = part.bottom - part.top;
            if (at_edge >= 2 * (wide + deep)) {
                at_edge -= 2 * (wide + deep);
                continue;
            }
            // Along its far side and its near one, and then along both others
            const bool is_level = at_edge < 2 * wide, other = is_level ? at_edge >= wide : at_edge - 2 * wide >= deep;
            const float along = is_level ? at_edge - (other ? wide : 0) : at_edge - 2 * wide - (other ? deep : 0);
            const Particle edge = is_level ? at(sight, static_cast<double>(part.left + along), static_cast<double>(other ? part.bottom : part.top))
                                           : at(sight, static_cast<double>(other ? part.right : part.left), static_cast<double>(part.top + along));
            const float way = is_level ? (other ? kNear : -kNear) : other ? kRight : 2 * kNear;
            if (!is_wet(edge)) roll_dust(edge, way + around(0, 0.5f), lands ? 9 : 5, lands ? 1.7f : 1.3f, dust_of(edge), lands ? 0.46f : 0.30f);
            if (lands && i % 4 == 0) add_chips(edge, 1, 0.5f, 0.7f, 0.6f, colour_of_walls(edge));
            break;
        }
    }
    return true;
}

}  // namespace beyond
