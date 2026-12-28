// What can be found and picked up. It glints now and then, some of it shines, and it answers with a small sparkle when somebody takes it.
// What comes out of a chest or is held up is a moment of its own (staging_finds.cpp).
#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/crystal_switch.h"
#include "view/effects.h"
#include "view/read.h"

namespace beyond {

namespace {

constexpr Colour kWhite{1.0f, 1.0f, 1.0f}, kGold{1.20f, 0.92f, 0.42f};

// How things of a kind shine: their colour, how much light is around them, and how often something small and bright leaves them, which
// rises or falls.
struct Shine {
    Colour colour = kWhite;
    float glow = 0;
    int every = 0;  // steps
    float up = 0;
};
constexpr Shine kShines[] = {
    {},                                          // kPlain
    {},                                          // kRupee: by its worth
    {},                                          // kGem: by its kind
    {{1.20f, 0.60f, 0.55f}},                     // kHeart
    {kGold},                                     // kGolden
    {{0.62f, 1.10f, 0.50f}, 0.08f, 50, 0.25f},   // kMagic
    {{0.52f, 0.66f, 1.25f}, 0.30f, 18, 0.22f},   // kCrystal
    {{1.25f, 1.00f, 0.38f}, 0.20f, 7, 0.10f},    // kStar
    {{1.05f, 0.84f, 1.10f}, 0.24f, 5, -0.14f},   // kFairy: her dust falls
};
constexpr Colour kRupees[] = {{0.60f, 1.10f, 0.45f}, {0.52f, 0.76f, 1.20f}, {1.20f, 0.52f, 0.48f}, {0.90f, 0.52f, 1.10f}, kWhite, {1.25f, 1.00f, 0.32f}};
constexpr Colour kGems[] = {{1.15f, 0.55f, 0.95f}, {0.85f, 0.45f, 1.15f}, {1.25f, 1.00f, 0.32f}, {0.42f, 1.10f, 1.15f}, {0.60f, 1.10f, 0.50f},
                            kWhite, {1.20f, 0.45f, 0.42f}, {0.50f, 0.66f, 1.20f}, kWhite};

Colour paled(const Colour& colour) { return colour * 0.45f + Colour{0.6f, 0.6f, 0.6f}; }

}  // namespace


bool Effects::watch_item(Sight& sight) {
    constexpr int kEvery = 210, kFloats = 9;  // steps between two glints, and ItemSpawnType::Float: out of a chest
    const Shine& shine = kShines[number_of(sight)];
    const int index = std::max(static_cast<int>(read(sight, known_.index)), 0);
    Colour colour = shine.colour;
    if (number_of(sight) == kRupee) colour = kRupees[std::min(index, static_cast<int>(std::size(kRupees)) - 1)];
    if (number_of(sight) == kGem) colour = kGems[std::min(index, static_cast<int>(std::size(kGems)) - 1)];
    const Particle middle = part_of(sight, 0, 0);
    wade(sight);
    if (read(sight, known_.spawning) > 0.5 && static_cast<int>(read(sight, known_.spawn_type)) == kFloats) {
        sight.colour = {0, 0, 0};
        return true;
    }
    sight.middle = middle;
    sight.colour = colour;
    if (now(sight, kEvery, sight.id * 53 % kEvery)) {
        // It is as flat as its picture, and mirrors a lamp where something round would.
        constexpr float kRound = 5, kWide = 1.4f, kMost = 0.5f;
        const Mirrored light = mirrored_in(middle, kRound);
        const auto inside = [&](float way) { return std::clamp(way * kWide, -kMost, kMost); };
        add_glint(before(sight, part_of(sight, inside(light.way.across), inside(light.way.down))), 3.6f, 18, light.is_lamp ? light.colour : paled(colour));
    }
    if (shine.glow > 0) {
        Particle behind = middle;
        behind.depth.row = kBehind;
        show_light(behind, 14, colour, shine.glow);
        show_pool(middle, 20, colour, shine.glow * 0.5f);
        light_around(sight, middle, 40, colour * (shine.glow * 0.7f));
    }
    if (shine.every > 0 && now(sight, shine.every)) {
        Particle mote = part_of(sight, around(0, 0.8f), around(0, 0.7f));
        mote.up = shine.up * between(0.6f, 1.3f);
        add_mote(mote, paled(colour));
    }
    return true;
}

// Something light that hangs in the air for a moment.
void Effects::add_mote(Particle mote, const Colour& colour) {
    mote.light = Particle::kShines;
    mote.sways = 0.12f;
    mote.wind = 0.3f;
    mote.drag = 0.004f;
    mote.size = between(0.35f, 0.65f);
    mote.life = static_cast<int>(between(34, 70));
    mote.opens = 5;
    mote.fades = 0.65f;
    mote.blinks = 0.3f;
    mote.colour = colour;
    mote.last = colour * 0.6f;
    add(mote, 0.7f);
}

// Only who stands beside it can have taken it. Others fall into a hole, or their time is over.
void Effects::leave_item(const Trace& sight) {
    constexpr double kNear = 26;
    const Colour& colour = sight.colour;
    const auto is_there = [&](const Player& player) { return player.sight.id != 0 && std::hypot(sight.x - player.sight.x, sight.row - player.sight.row) <= kNear; };
    if (colour.red <= 0 || std::none_of(players_.begin(), players_.end(), is_there)) return;
    Particle middle = sight.middle;
    middle.depth.row = 8;  // in front of him
    add_flash(middle, 14, 14, colour, 0.42f);
    for (int i = many(11); i > 0; i--) {
        const float way = between(0, 6.2832f), far = between(4, 11);
        Particle mote = middle;
        mote.x += std::cos(way) * far;
        mote.z += std::sin(way) * far * 0.8f + 6;
        mote.across = std::cos(way) * 0.10f;
        mote.up = between(0.35f, 0.95f);
        if (i % 4 == 0) add_glint(mote, between(3, 4.5f), static_cast<int>(between(14, 24)), paled(colour));
        else add_mote(mote, paled(colour));
    }
}

// Rings of light and small sparks rise from the plate.
bool Effects::watch_warp(Sight& sight) {
    constexpr Colour kWarm{1.25f, 0.82f, 0.55f};
    constexpr double kHalf = 8;
    if (sight.instance->image_alpha <= 0 || !sight.instance->visible) return true;
    Particle middle = at(sight, sight.instance->x + kHalf, sight.instance->y + kHalf, 1);
    if (now(sight, 66)) add_ring(middle, 17, 60, kWarm, 0.32f);
    if (!now(sight, 7)) return true;
    const float way = between(0, 6.2832f), far = std::sqrt(chance()) * 8;
    middle.x += std::cos(way) * far;
    middle.y += std::sin(way) * far;
    middle.up = between(0.2f, 0.6f);
    add_mote(middle, kWarm);
    return true;
}

// The half that waits for its other one hovers there, and flashes all the time.
bool Effects::watch_kinstone(Sight& sight) {
    constexpr double kAside = -4, kOver = -6, kReach = 10;  // of its middle, in the flat picture
    Polished half;
    half.x = read(sight, known_.half_x, sight.instance->x) + kAside;
    half.y = read(sight, known_.half_y, sight.instance->y) + kOver;
    half.middle = before(sight, on(sight, half.x, half.y));
    half.reach = kReach;
    half.round = 5.5f;
    half.every = 12;
    polished_.push_back(half);
    return watch_item(sight);
}

// The ball on its stand throws light into the room when somebody hits it.
bool Effects::watch_switch(Sight& sight) {
    constexpr Colour kRed{1.25f, 0.45f, 0.42f}, kBlue{0.50f, 0.62f, 1.30f};
    Polished ball;
    ball.middle = before(sight, at(sight, pixel_of(*sight.instance, -1, 0).x + kSwitchX, sight.foot + kSwitchY, kSwitchBallHigh));
    ball.x = sight.instance->x;
    ball.y = sight.instance->y - 11;
    ball.reach = 8;
    ball.round = static_cast<float>(kSwitchBall);
    ball.every = 24;
    polished_.push_back(ball);
    if (sight.age == 0 || std::floor(sight.picture) == std::floor(sight.last_picture)) return true;
    const Colour& colour = sight.picture < 1 ? kRed : kBlue;
    const Particle middle = part_of(sight, 0, -0.3f);
    add_flash(middle, 24, 20, colour, 0.55f);
    add_ring(at(sight, sight.instance->x, sight.foot, 1), 26, 24, colour, 0.5f);
    const Mirrored light = mirrored_in(ball.middle, ball.round);
    add_glint(on_round(ball.middle, ball.round, light.way), ball.round, 18, light.colour);
    add_sparks(middle, 9, 1.5f, paled(colour));
    return true;
}

// The two great ones stand in light, and fine dust sinks from their wings.
bool Effects::watch_great_fairy(Sight& sight) {
    constexpr Colour kPale{1.0f, 0.86f, 0.98f}, kGreen{0.70f, 1.10f, 0.72f};
    const float there = std::min(sight.instance->image_alpha, 1.0f);
    if (there <= 0) return true;
    const bool is_queen = number_of(sight) > 0;
    const Colour& colour = is_queen ? kGreen : kPale;
    Particle middle = part_of(sight, 0, -0.2f);
    middle.depth.row = kBehind;
    show_light(middle, is_queen ? 38 : 26, colour, 0.08f * there);
    if (is_queen) show_pool(middle, 44, colour, 0.08f * there);  // The other one hovers over water, and the lamp there is hers (Staging::float_over_pool).
    if (chance() > there || !now(sight, is_queen ? 3 : 4)) return true;
    Particle mote = part_of(sight, around(0, 1.3f), around(-0.3f, 0.8f));
    mote.up = is_queen ? between(0.05f, 0.35f) : -between(0.08f, 0.22f);
    add_mote(mote, paled(colour));
    return true;
}

}  // namespace beyond
