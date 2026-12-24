// The great enemies: stone that comes alive, breaks and stamps, a worm in the sand, one on a tower, and the magician.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr Colour kStone{0.62f, 0.60f, 0.68f}, kSpirit{0.58f, 0.50f, 1.25f}, kSpark{1.25f, 0.92f, 0.42f};
constexpr Colour kWarm{1.25f, 0.70f, 0.26f}, kCold{0.42f, 0.86f, 1.25f}, kDark{0.10f, 0.05f, 0.16f};
constexpr Colour kDeepEarth{0.34f, 0.28f, 0.13f};  // which one sees at once on light sand

}  // namespace

// --- Statues ---------------------------------------------------------------------------------------------------------

// Before they jump for the first time they shake, and the dust of a long time falls off them. Each of them is as heavy as a wall.
bool Effects::watch_great_statue(Sight& sight) {
    constexpr int kShakes = 1;  // EnemyState
    const bool lands = sight.age > 0 && sight.held[1] > 0 && read(sight, known_.height) <= 0;  // watch_enemy()
    if (lands) {
        const Particle foot = foot_of(sight);
        stir_up(foot, 10, 30, 4.4f, 0.32f);  // six of them land at once
        add_chips(foot, 4, 1.4f, 1.6f, 1.1f, colour_of_walls(foot));
    }
    if (read_whole(sight.instance->find(known_.state), 0) == kShakes) {
        Particle body = middle_of(sight);
        body.x += around(0, 13);
        body.z += around(0, 11) * kUpright;
        body.depth.row = 3;
        if (now(sight, 5, sight.id % 5)) add_chips(body, 1, 0.25f, 0.1f, 0.8f, kStone);
        if (now(sight, 8, sight.id % 8)) stir_up(foot_of(sight), 1, 14, 2.2f, 0.34f);
    }
    return watch_enemy(sight);
}

// It falls into four parts that drift away from each other and dissolve. In the game all of them blink from blue to red, to gold and to white.
// Here each piece has one of these colours, so that nothing flickers.
bool Effects::watch_broken_statue(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr int kParts = 4;
    constexpr float kFrom = 7.5f, kHalf = 7, kFast = 1.0f / 3, kTakes = 32;
    constexpr Colour kBlue{0.34f, 0.36f, 1.20f}, kViolet{0.62f, 0.52f, 1.25f};
    constexpr Colour kOthers[] = {{1.20f, 0.22f, 0.20f}, {0.80f, 0.70f, 0.20f}, {1.1f, 1.1f, 1.25f}};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 14;
    add_flash(middle, 30, 14, kViolet, 0.16f);
    for (int part = 0; part < kParts; part++) {
        const float across = part % 2 ? 1.0f : -1.0f, up = part < 2 ? 1.0f : -1.0f;
        for (int i = many(24); i > 0; i--) {
            // What is near its edge goes first.
            const float way = between(0, kRound), far = std::sqrt(chance());
            Particle piece = middle;
            piece.shape = i % 2 ? Particle::kShard : Particle::kStone;
            piece.light = Particle::kBurns;
            piece.seed = static_cast<uint8_t>(between(0, 39));
            piece.x += across * kFrom + std::cos(way) * far * kHalf;
            piece.z += (up * kFrom + std::sin(way) * far * kHalf) * kUpright;
            piece.across = across * kFast + around(0, 0.05f);
            piece.up = (up * kFast + around(0, 0.05f)) * kUpright;
            piece.size = between(1.4f, 2.7f) * (1.2f - 0.4f * far);
            piece.turn = between(0, kRound);
            piece.spin = around(0, 0.09f);
            piece.life = static_cast<int>(kTakes * (1.05f - 0.55f * far * far) * between(0.75f, 1));
            piece.grows = -0.75f * piece.size / static_cast<float>(piece.life);
            piece.fades = 0.25f;
            piece.colour = piece.last = i % 8 == 7 ? kOthers[i / 8 % 3] : i % 3 == 2 ? kViolet : kBlue;
            add(piece);
        }
    }
    return false;
}

// --- The worm --------------------------------------------------------------------------------------------------------

// Lumps that something pushes up from below. They are higher towards the middle, and none of them lies still.
void Effects::show_heap(const Particle& middle, float half, float wild, float time, const Colour& colour) {
    constexpr int kLumps = 19;
    constexpr float kNext = 2.4f;  // radians, so that no two of them are at the same place
    const auto own = [](int number, int which) { return static_cast<float>(beyond::chance(number, which, 57)); };
    Particle hollow = middle;
    hollow.shape = Particle::kPool;
    hollow.size = half * 1.35f;
    hollow.y -= hollow.size * 0.22f;  // a shadow lies a little in front of what throws it, but this one is all around
    hollow.strength = 0.01f;
    hollow.shades = 0.62f;
    hollow.under = hollow.z;
    show(hollow);
    for (int i = 0; i < kLumps; i++) {
        const float part = std::sqrt((static_cast<float>(i) + 0.5f) / kLumps), way = static_cast<float>(i) * kNext + 0.5f * own(i, 1), beat = time * 0.33f + own(i, 2) * kRound;
        Particle lump = middle;
        lump.shape = Particle::kStone;
        lump.seed = static_cast<uint8_t>(own(i, 3) * (Particle::kBlock - 1));
        lump.x += std::cos(way) * part * half;
        lump.y += std::sin(way) * part * half * 0.72f;
        lump.z += (1 - part * part) * half * 0.55f + wild * (0.5f + 0.5f * std::sin(beat));
        lump.size = half * (0.40f - 0.16f * part) * (0.8f + 0.4f * own(i, 4));
        lump.turn = own(i, 5) * kRound + 0.10f * wild * std::sin(beat * 0.7f);
        lump.colour = lump.last = colour * (0.34f + 0.26f * own(i, 6) + 0.16f * (1 - part));
        show(lump);
    }
}

// The sand heaves where it will come out, wider and wilder until it does. That has to be seen.
bool Effects::watch_heaving_sand(Sight& sight) {
    constexpr float kGrows = 40;
    const bool is_close = number_of(sight) > 0;
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sight.instance->sprite);
    const Particle middle = at(sight, sight.instance->x, sight.instance->y);
    const Colour sand = dust_of(middle), earth = as_there(middle, kDeepEarth, Matter::kEarth);
    const float half = sprite ? static_cast<float>(sprite->width) * 0.42f : 9, grown = is_close ? 1 : std::min(0.4f + static_cast<float>(sight.age) / kGrows, 1.0f);
    show_heap(middle, half * grown, is_close ? 3.0f : 1.6f, static_cast<float>(sight.age), earth);
    Particle place = middle;
    place.x += around(0, half * 0.7f);
    place.y += around(0, half * 0.4f);
    place.z += 3;
    if (now(sight, is_close ? 2 : 5)) add_chips(place, 1, 0.7f, is_close ? 2.6f : 1.5f, 1.2f, earth);
    if (now(sight, is_close ? 5 : 9)) add_dust(place, 3, is_close ? 20 : 12, 3.6f, sand, 0.36f);
    return false;
}

// It shoots out of the floor.
bool Effects::watch_sand_fountain(Sight& sight) {
    Particle middle = at(sight, sight.instance->x, sight.instance->y);
    const Colour sand = dust_of(middle), crumbs = crumbs_of(middle);
    if (sight.age == 0) {
        Particle lump = middle;
        lump.shape = Particle::kStone;
        lump.size = 3.4f;
        lump.shades = 0.35f;
        lump.colour = lump.last = as_there(middle, kDeepEarth, Matter::kEarth) * 0.8f;
        fan_out(middle, lump, 30, 1);
        add_dust(middle, 16, 34, 3.6f, sand, 0.55f);
        for (int i = many(30); i > 0; i--) {
            Particle grain = middle;
            const float way = between(0, kRound), fast = between(0.3f, 1.5f);
            grain.x += std::cos(way) * 5;
            grain.y += std::sin(way) * 3;
            grain.shape = i % 3 ? Particle::kGrain : Particle::kStone;
            grain.seed = static_cast<uint8_t>(between(0, 63));
            grain.across = std::cos(way) * fast;
            grain.down = std::sin(way) * fast * 0.7f;
            grain.up = between(1.6f, 4.6f);
            grain.weight = 0.16f;
            grain.bounce = 0.2f;
            grain.size = i % 3 ? between(0.4f, 0.8f) : between(0.9f, 1.9f);
            grain.turn = between(0, kRound);
            grain.spin = around(0, 0.3f);
            grain.life = static_cast<int>(between(50, 90));
            grain.fades = 0.3f;
            grain.shades = i % 3 ? 0 : 0.35f;
            grain.colour = grain.last = crumbs * between(0.75f, 1.15f);
            add(grain);
        }
    }
    if (now(sight, 3)) {
        Particle cloud = middle;
        cloud.x += around(0, 9);
        cloud.z += between(4, 16);
        add_cloud(cloud, 9, 2, sand, sand * 0.8f, 0.42f);
    }
    return false;
}

// Rocks that roll away from there.
bool Effects::watch_rolling_rock(Sight& sight) {
    if (now(sight, 4)) {
        const Particle foot = at(sight, sight.instance->x + 4, sight.foot + 6);
        stir_up(foot, 1, 5, 1.6f, 0.40f);
    }
    if (now(sight, 9)) add_chips(at(sight, sight.instance->x + 4, sight.foot + 5), 1, 0.4f, 1.0f, 0.7f, kStone);
    return true;
}

void Effects::leave_rolling_rock(Sight& sight) {
    Particle middle;
    middle.depth = sight.depth;
    middle.x = static_cast<float>(sight.x) + 4;
    middle.y = static_cast<float>(sight.row) + 4;
    middle.z = static_cast<float>(sight.z) + 5;
    add_chips(middle, 6, 1.0f, 1.7f, 1.6f, {0.50f, 0.54f, 0.46f});
    stir_up(middle, 4, 9, 2, 0.40f);
}

// The worm on the tower runs on many legs and never stands still. Where it meets the wall its shell strikes sparks.
bool Effects::watch_tower_worm(Sight& sight) {
    float& met = sight.held[3];
    const bool meets = read(sight, known_.meets_across) > 0.5 || read(sight, known_.meets_down) > 0.5;
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y), far = std::hypot(across, down);
    const Particle foot = foot_of(sight);
    if (far > 0.3f && now(sight, 6)) {
        Particle leg = foot;
        leg.x += around(0, 12) - across * 4;
        leg.y += around(0, 6) - down * 4;
        stir_up(leg, 1, 5, 2, 0.36f);
    }
    if (meets && met <= 0 && far > 0.3f) {
        Particle head = middle_of(sight);
        head.x += across / far * 14;
        head.z -= down / far * 12 * kUpright;
        head.depth.row = 8;
        add_sparks(head, 9, 1.8f, kSpark);
        add_flash(head, 9, 7, kSpark, 0.4f);
        met = 14;
    }
    met -= static_cast<float>(passed_);
    return watch_enemy(sight);
}

// --- The magician ----------------------------------------------------------------------------------------------------

// Which of both colours his magic has at the moment. They change all the time.
const Colour& Effects::magic_of_boss() const {
    Instance* const boss = magician_ >= 0 ? world_.first(magician_) : nullptr;
    return boss && read_number(boss->find(known_.energy_palette), 0) > 0.5 ? kCold : kWarm;
}

// A ball that he throws. It can be hit back, so one has to see where it is: the game's picture stays in its light.
bool Effects::watch_energy_ball(Sight& sight) {
    const Colour colour = number_of(sight) > 0 ? kCold : magic_of_boss();
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = kBehind;
    show_light(middle, 20, colour, 0.24f);
    show_pool(middle, 32, colour, 0.08f);
    draw_trail(sight, middle, 7, 15, colour, 0.50f);
    if (now(sight, 2)) {
        Particle star = middle;
        star.x += around(0, 7);
        star.z += around(0, 7) * kUpright;
        add_glint(star, between(1.8f, 3.6f), static_cast<int>(between(8, 18)), colour);
    }
    if (number_of(sight) == 0 && now(sight, 7)) crackle(middle, 10, 10, colour);
    return true;
}

// The wreath of lightning over him.
bool Effects::watch_gravity_ball(Sight& sight) {
    constexpr int kOpen = 2;  // the first picture with all of it
    const Colour colour = magic_of_boss();
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 4;
    if (sight.picture < 1) return true;
    show_light(middle, 30, colour, 0.20f);
    show_pool(middle, 56, colour, 0.10f);
    if (sight.picture < kOpen) return true;
    if (now(sight, 5)) crackle(middle, 17, 17, colour);
    if (now(sight, 13)) {
        // One of them reaches the floor.
        const float way = between(0.2f, 2.9f), far = between(34, 62);
        Particle tip = middle;
        tip.x += std::cos(way) * far;
        tip.y += std::sin(way) * far * 0.7f;
        bool low = false;
        tip.z = std::max(ground(this, tip.x, tip.y, low), static_cast<float>(sight.z));
        tip.depth.row = 0;
        add_bolt(middle, tip, 1.5f, 10, colour, 3);
        add_flash(tip, 9, 9, colour, 0.5f);
        add_sparks(tip, 5, 1.2f, colour);
        add_lamp(tip, 40, colour * 0.5f, 10, 4);
    }
    return true;
}

// The black ball that he becomes: darkness trails behind it, and light bends around its rim.
bool Effects::watch_dark_ball(Sight& sight) {
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = kBehind;
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sight.instance->sprite);
    const float half = sprite ? static_cast<float>(sprite->width) * 0.5f : 8;
    show_light(middle, half * 2.1f, kSpirit, 0.34f + 0.05f * std::sin(static_cast<float>(sight.age) * 0.3f));
    show_pool(middle, half * 2.6f, kSpirit, 0.08f);
    if (now(sight, 2)) {
        Particle smoke = middle;
        smoke.shape = Particle::kPuff;
        smoke.light = Particle::kBurns;
        smoke.seed = static_cast<uint8_t>(between(0, 63));
        smoke.x += around(0, 5);
        smoke.z += around(0, 5) * kUpright;
        smoke.up = between(0.05f, 0.25f);
        smoke.size = between(5, 8);
        smoke.grows = -0.09f;
        smoke.life = static_cast<int>(between(20, 34));
        smoke.fades = 0.7f;
        smoke.strength = 0.62f;
        smoke.colour = smoke.last = kDark;
        add(smoke, 0.9f);
    }
    if (now(sight, 3)) add_motes(middle, 1, 9, kSpirit);
    return true;
}

// --- Coming back to life ---------------------------------------------------------------------------------------------

// Light flies around the player and brings him back. In the game these are four stars.
bool Effects::watch_revival(Sight& sight) {
    constexpr float kFar = 16, kFast = 0.42f, kLong = 4.2f, kOld = 10;
    constexpr int kParts = 20;
    constexpr Colour kLife{0.90f, 1.10f, 0.72f};
    const Instance& self = *sight.instance;
    const float turn = static_cast<float>(sight.age) * kFast;
    const auto at_turn = [&](float where, float out) { return on(sight, self.x + std::cos(where) * out, self.y - std::sin(where) * out); };
    Band& band = find_band(sight);
    band.kind = Band::kBlade;
    band.colour = kLife;
    band.hot = kLife * 0.6f + Colour{0.35f, 0.35f, 0.35f};
    band.life = kOld + 2;
    band.covers = 0.2f;
    band.nodes.clear();
    for (int i = 0; i <= kParts; i++) {
        const float back = 1 - static_cast<float>(i) / static_cast<float>(kParts), where = turn - back * kLong;
        const float inner = kFar * (0.78f + 0.16f * back);
        if (i == 0) band.begin(at_turn(where, inner), at_turn(where, kFar));
        else band.go_on(at_turn(where, inner), at_turn(where, kFar), kFar * kLong / static_cast<float>(kParts), back * kOld);
    }
    Particle middle = on(sight, self.x, self.y);
    show_light(at_turn(turn, kFar * 0.9f), 9, kLife, 0.24f);
    show_pool(middle, 30, kLife, 0.14f);
    if (now(sight, 2)) {
        Particle mote = at_turn(turn, kFar);
        mote.up = between(0.2f, 0.7f);
        add_mote(mote, kLife);
    }
    return false;
}

// Three crystals open the last gate: light goes with each of them, and where it strikes it breaks.
bool Effects::watch_last_crystals(Sight& sight) {
    constexpr Colour kBlue{0.56f, 0.70f, 1.25f};
    constexpr Colour kPieces[3] = {{0.52f, 0.62f, 1.10f}, {0.70f, 0.80f, 1.15f}, {0.40f, 0.44f, 0.95f}};
    if (read(sight, known_.crystals_begin) < 0.5) return true;  // until then the game shows none
    const Value *const across = sight.instance->find(known_.crystal_x), *const down = sight.instance->find(known_.crystal_y);
    const Value *const high = sight.instance->find(known_.crystal_z), *const there = sight.instance->find(known_.crystal_visible);
    const int count = std::min({read_length(across), read_length(down), read_length(high), read_length(there), 3});
    for (int i = 0; i < count; i++) {
        const double x = read_number(read_item(across, i), 0), y = read_number(read_item(down, i), 0), up = read_number(read_item(high, i), 0) + 7;
        Particle middle = over(sight, x, y, up);
        middle.depth.row = 2;
        float& was = sight.held[i];
        const bool is_there = read_number(read_item(there, i), 0) > 0.5;
        if (is_there) {
            Particle halo = middle;  // around it, not over it
            halo.depth.level = halo.depth.low ? kLevelLower : kLevelUpper;
            halo.depth.row = -2;
            show_light(halo, 15, kBlue, 0.12f);
            show_pool(at(sight, x, y), 20, kBlue, 0.08f);
            if (now(sight, 9, i)) {
                Particle mote = middle;
                mote.x += around(0, 4);
                mote.z += around(0, 6);
                mote.up = -0.1f;
                add_mote(mote, kBlue);
            }
        } else if (was > 0) {
            add_flash(middle, 44, 26, kBlue, 0.5f);
            add_shards(middle, 8, 7, kPieces);
            add_splinters(middle, 12, 7, {0.85f, 0.92f, 1.15f});
            add_sparks(middle, 16, 2.8f, kSpark);
            add_motes(middle, 18, 20, kBlue);
            add_lamp(middle, 130, kBlue * 0.7f, 36, 0);
        }
        was = is_there ? 1.0f : 0.0f;
    }
    return true;
}

}  // namespace beyond
