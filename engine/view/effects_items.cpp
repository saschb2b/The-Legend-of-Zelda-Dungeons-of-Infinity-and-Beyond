// What can be found and picked up. It glints now and then, some of it shines, and it answers with a small sparkle when somebody takes it.
// What comes out of a chest or is held up is a moment of its own (staging_finds.cpp).
#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/effects.h"
#include "view/lighting.h"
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

// A place of its picture, from -1 at its left or upper end to 1.
Particle Effects::part_of(const Sight& sight, float across, float down) const {
    const Instance& self = *sight.instance;
    const Drawing::Sprite* const sprite = drawing_.find_sprite(self.sprite);
    if (!sprite) return on(sight, self.x, self.y);
    const double left = static_cast<double>(self.x) - sprite->origin_x, top = static_cast<double>(self.y) - sprite->origin_y;
    Particle place = on(sight, left + sprite->width * (0.5 + 0.5 * static_cast<double>(across)), top + sprite->height * (0.5 + 0.5 * static_cast<double>(down)));
    place.depth.row = 1;
    return place;
}

bool Effects::watch_item(Sight& sight) {
    constexpr int kEvery = 210, kFloats = 9;  // steps between two glints, and ItemSpawnType::Float: out of a chest
    const Shine& shine = kShines[number_of(sight)];
    const int index = std::max(static_cast<int>(read(sight, known_.index)), 0);
    Colour colour = shine.colour;
    if (number_of(sight) == kRupee) colour = kRupees[std::min(index, static_cast<int>(std::size(kRupees)) - 1)];
    if (number_of(sight) == kGem) colour = kGems[std::min(index, static_cast<int>(std::size(kGems)) - 1)];
    const Particle middle = part_of(sight, 0, 0);
    if (read(sight, known_.spawning) > 0.5 && static_cast<int>(read(sight, known_.spawn_type)) == kFloats) {
        sight.held[0] = 0;
        return true;
    }
    remember(sight, middle, colour);
    // What the game hides in the dark does not give itself away.
    const float shown = lighting_.shown_at(middle.x, middle.y);
    if (now(sight, kEvery, sight.id * 53 % kEvery)) {
        Particle star = part_of(sight, -0.35f, -0.45f);
        star.strength = shown;
        add_glint(star, 3.6f, 18, paled(colour));
    }
    if (shine.glow > 0) {
        Particle behind = middle;
        behind.depth.row = -1;
        show_light(behind, 14, colour, shine.glow * shown);
        show_pool(middle, 20, colour, shine.glow * 0.5f * shown);
    }
    if (shine.every > 0 && now(sight, shine.every)) {
        Particle mote = part_of(sight, around(0, 0.8f), around(0, 0.7f));
        mote.up = shine.up * between(0.6f, 1.3f);
        mote.strength = shown;
        add_mote(mote, paled(colour));
    }
    return true;
}

// For when it is gone and nobody knows any more what it was.
void Effects::remember(Sight& sight, const Particle& middle, const Colour& colour) const {
    sight.held[0] = colour.red;
    sight.held[1] = colour.green;
    sight.held[2] = colour.blue;
    sight.held[3] = middle.z;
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
void Effects::leave_item(Sight& sight) {
    constexpr double kNear = 26;
    if (sight.held[0] <= 0 || std::hypot(sight.x - player_.x, sight.row - player_.row) > kNear) return;
    const Colour colour{sight.held[0], sight.held[1], sight.held[2]};
    Particle middle;
    middle.depth = sight.depth;
    middle.depth.row = 8;  // in front of him
    middle.x = static_cast<float>(sight.x);
    middle.y = static_cast<float>(sight.row);
    middle.z = sight.held[3];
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

// The ball on its stand throws light into the room when somebody hits it.
bool Effects::watch_switch(Sight& sight) {
    constexpr Colour kRed{1.25f, 0.45f, 0.42f}, kBlue{0.50f, 0.62f, 1.30f};
    if (sight.age == 0 || std::floor(sight.picture) == std::floor(sight.last_picture)) return true;
    const Colour& colour = sight.picture < 1 ? kRed : kBlue;
    const Particle middle = part_of(sight, 0, -0.3f);
    add_flash(middle, 24, 20, colour, 0.55f);
    add_ring(at(sight, sight.instance->x, sight.foot, 1), 26, 24, colour, 0.5f);
    add_glint(middle, 8, 18, paled(colour));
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
    middle.depth.row = -1;
    show_light(middle, is_queen ? 40 : 28, colour, 0.22f * there);
    show_pool(middle, is_queen ? 46 : 34, colour, 0.14f * there);
    if (chance() > there || !now(sight, is_queen ? 3 : 4)) return true;
    Particle mote = part_of(sight, around(0, 1.3f), around(-0.3f, 0.8f));
    mote.up = is_queen ? between(0.05f, 0.35f) : -between(0.08f, 0.22f);
    add_mote(mote, paled(colour));
    return true;
}

}  // namespace beyond
