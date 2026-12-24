// Water: what falls into it, wades through it or comes out of it, and what boils at the foot of a waterfall.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "view/water.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr Colour kFoam{0.92f, 0.98f, 1.05f}, kGreenFoam{0.42f, 0.90f, 0.58f}, kBubble{0.56f, 0.72f, 1.25f};  // what flies in balls, blue at its rim
}  // namespace

float Effects::shown_there(const Particle& place) const {
    return lighting_.shown_at(static_cast<double>(place.x), static_cast<double>(place.y));
}

bool Effects::is_water(double x, double y) const {
    const auto lies_in = [&](const Rectangle& pond) {
        return x >= static_cast<double>(pond.left) && x < static_cast<double>(pond.right) && y >= static_cast<double>(pond.top) && y < static_cast<double>(pond.bottom);
    };
    return rooms_.has_liquid(x, y) || std::any_of(ponds_.begin(), ponds_.end(), lies_in);
}

// Of its drops: a thin layer of water has hardly any colour of its own. Only the old water of the mines is green even there.
Colour Effects::water_of(const Particle& place) const {
    const RoomModel* const room = rooms_.room_at(place.x, place.y);
    const Liquid liquid = rooms_.liquid_at(place.x, place.y);
    const LiquidLook& look = look_of(liquid == Liquid::kNone ? Liquid::kBlue : liquid, rooms_.floor(), room && room->place.is_outdoors);
    const Colour clear = liquid == Liquid::kGreen ? Colour{0.20f, 0.36f, 0.27f} : Colour{0.46f, 0.51f, 0.54f};
    return Colour{look.web[0], look.web[1], look.web[2]} * 0.34f + Colour{look.shallow[0], look.shallow[1], look.shallow[2]} * 0.20f + clear;
}

Colour Effects::foam_of(const Particle& place) const { return rooms_.liquid_at(place.x, place.y) == Liquid::kGreen ? kGreenFoam : kFoam; }

// They jump up, fall back and are gone. `far` and `high` are pixels of the flat picture.
void Effects::add_drops(const Particle& from, int count, float far, float high, const Colour& colour) {
    constexpr float kWeight = 0.17f;
    const float begin = between(0, kRound);
    const int most = many(static_cast<float>(count));
    for (int i = 0; i < most; i++) {
        const float dice = chance(), part = dice * dice, way = begin + kRound * (static_cast<float>(i) + around(0, 1.3f)) / static_cast<float>(most);
        const float up = std::sqrt(2 * kWeight * high * kUpright * (0.35f + 0.65f * part)), flight = 2 * up / kWeight;
        const float out = far * between(0.25f, 1.1f) * (1.2f - 0.5f * part) / flight;
        Particle drop = from;
        drop.shape = Particle::kStreak;
        drop.x += std::cos(way) * far * 0.15f;
        drop.y += std::sin(way) * far * 0.10f;
        drop.across = std::cos(way) * out;
        drop.down = std::sin(way) * out * 0.7f;
        drop.up = up;
        drop.weight = kWeight;
        drop.size = between(0.16f, 0.32f) + (i % 5 == 0 ? 0.16f : 0);
        drop.life = static_cast<int>(flight);
        drop.fades = 0.12f;
        drop.strength = 0.8f;
        drop.colour = drop.last = colour * between(0.9f, 1.25f);
        add(drop, 0.8f);
    }
}

// How far the next shore is, or `most`.
float Effects::open_water(const Particle& place, float most) const {
    constexpr int kWays = 8;
    constexpr float kStep = 3;
    for (float far = kStep; far < most; far += kStep) {
        for (int i = 0; i < kWays; i++) {
            const float way = kRound * static_cast<float>(i) / kWays;
            if (!is_water(place.x + std::cos(way) * far, place.y + std::sin(way) * far)) return far;
        }
    }
    return most;
}

// One that runs out on the water, as far as there is some.
void Effects::add_wave(const Particle& from, float size, int life, const Colour& colour, float strength, int later) {
    constexpr float kSmallest = 5;
    Particle wave = from;
    wave.shape = Particle::kRing;
    wave.light = Particle::kShines;
    wave.seed = Particle::kWave;
    wave.z += 0.4f;
    wave.size = std::max(std::min(size, open_water(from, size) + 1.5f), kSmallest);
    wave.age = -later;
    wave.life = life;
    wave.fades = 0.85f;
    wave.strength = strength;
    wave.colour = wave.last = colour * shown_there(from);
    add(wave, 0.6f);
}

// White water that comes up for a moment.
void Effects::add_foam(const Particle& from, int count, float far, float size, float strength) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        const float way = between(0, kRound), out = std::sqrt(chance()) * far;
        Particle foam = from;
        foam.shape = Particle::kPuff;
        foam.seed = static_cast<uint8_t>(between(0, 63));
        foam.x += std::cos(way) * out;
        foam.y += std::sin(way) * out * 0.6f;
        foam.z += size * 0.6f;
        foam.across = std::cos(way) * 0.16f;
        foam.down = std::sin(way) * 0.10f;
        foam.up = between(0, 0.12f);
        foam.drag = 0.05f;
        foam.wind = 0.3f;
        foam.size = size * between(0.7f, 1.2f);
        foam.grows = size * 0.02f;
        foam.life = static_cast<int>(between(18, 34));
        foam.opens = 3;
        foam.fades = 0.85f;
        foam.strength = strength;
        foam.colour = foam.last = foam_of(foam);
        add(foam, 0.5f);
    }
}

// Something falls into it: a crown of drops, a column that comes up in its middle, waves, and foam. `size` is as wide as it was.
void Effects::splash(const Particle& place, float size) {
    const Colour colour = water_of(place);
    add_drops(place, static_cast<int>(9 + size * 1.5f), size * 1.5f, size * 1.4f, colour);
    add_drops(place, static_cast<int>(3 + size * 0.4f), size * 0.25f, size * 2.2f, colour);
    add_foam(place, static_cast<int>(3 + size * 0.4f), size * 0.7f, size * 0.28f, 0.36f);
    for (int i = 0; i < 3; i++) add_wave(place, size * (1.6f + 0.5f * static_cast<float>(i)), 34 + 8 * i, colour, 0.58f - 0.14f * static_cast<float>(i), 2 + i * 10);
}

// Whatever is in it up to the knees.
void Effects::wade(Sight& sight) {
    const bool was = sight.wades;
    sight.wades = read(sight, known_.in_water) > 0.5;
    if (!sight.wades) return;
    const Particle foot = foot_of(sight);
    const Colour colour = water_of(foot);
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y), far = std::hypot(across, down);
    if (!was && sight.age > 0) splash(foot, 6);
    if (far > 0.2f) {
        if (now(sight, 9)) {
            Particle leg = foot;
            leg.x += around(0, 3) + across / far * 3;
            leg.y += down / far * 2;
            leg.depth.row = 2;
            add_drops(leg, 3, 6, 3.2f, colour);
        }
        if (now(sight, 13)) add_wave(foot, 13, 40, colour, 0.34f, 0);
    } else if (now(sight, 70)) {
        add_wave(foot, 11, 60, colour, 0.20f, 0);
    }
}

// Something thrown into a pond.
bool Effects::watch_water_splash(Sight& sight) {
    if (sight.age == 0) splash(at(sight, sight.instance->x, sight.instance->y), 9);
    return false;
}

// --- Zora ------------------------------------------------------------------------------------------------------------

// Before he comes, the water turns and boils.
bool Effects::watch_zora(Sight& sight) {
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sight.instance->sprite);
    const bool wakes = sprite && std::find(wakings_, wakings_ + 2, sight.instance->sprite) != wakings_ + 2;
    Particle middle = at(sight, sight.instance->x, sight.instance->y);
    const Colour colour = water_of(middle);
    if (read(sight, known_.started, 1) < 0.5) return true;  // the game draws nothing yet
    if (!wakes) {
        if (now(sight, 34)) add_wave(middle, 24, 56, colour, 0.26f, 0);
        return true;
    }
    const float half = static_cast<float>(sprite->width) * 0.62f;
    show_whirl(middle, half, static_cast<float>(sight.age) * 0.085f, colour);
    if (now(sight, 3)) {
        Particle place = middle;
        const float way = between(0, kRound), far = std::sqrt(chance()) * half * 0.8f;
        place.x += std::cos(way) * far;
        place.y += std::sin(way) * far * 0.8f;
        add_drops(place, 2, 3, 3 + half * 0.25f, colour);
        if (chance() < 0.4f) add_foam(place, 1, 2, 2.4f, 0.4f);
    }
    if (now(sight, 12)) add_wave(middle, half * 1.6f, 34, colour, 0.34f, 0);
    return false;
}

// Foam that is drawn into its middle, in arms of which none is like another, and in flecks between them. It lies on the water.
void Effects::show_whirl(const Particle& middle, float half, float turn, const Colour& colour) {
    constexpr int kArms = 5, kParts = 10, kFlecks = 16;
    constexpr float kTurns = 3.2f;  // radians, from its edge to its middle
    const Colour bright = (colour * 0.35f + kFoam * 0.65f) * shown_there(middle);
    const auto own = [](int number, int which) { return static_cast<float>(beyond::chance(number, which, 41)); };
    const auto edge = [&](int arm, int part, float side) {
        const float along = static_cast<float>(part) / kParts, from = 0.55f + 0.5f * own(arm, 1), far = half * from * (1 - along * 0.92f);
        const float way = turn * (0.9f + 0.2f * own(arm, 2)) + kRound * (static_cast<float>(arm) + 0.7f * own(arm, 3)) / kArms + along * kTurns;
        const float wide = half * (0.06f + 0.10f * own(arm, 4)) * std::sin(along * 3.1416f) * (0.75f + 0.25f * std::sin(along * 17 + turn)) * side;
        const float x = middle.x + std::cos(way) * (far + wide), y = middle.y + std::sin(way) * (far + wide);
        const float strength = side == 0 && is_water(x, y) ? 0.46f + 0.36f * own(arm, 5) : 0;
        return ParticleDrawing::Piece::Point{x, y, middle.z + 0.6f, bright, strength};
    };
    for (int arm = 0; arm < kArms; arm++) {
        for (int part = 0; part < kParts; part++) {
            for (const float side : {-1.0f, 1.0f}) {
                ParticleDrawing::Piece& piece = pieces_.emplace_back();
                piece.points[0] = edge(arm, part, 0);
                piece.points[1] = edge(arm, part, side);
                piece.points[2] = edge(arm, part + 1, side);
                piece.points[3] = edge(arm, part + 1, 0);
                piece.depth = middle.depth;
                piece.covers = 0.6f;
            }
        }
    }
    for (int i = 0; i < kFlecks; i++) {
        const float along = std::fmod(own(i, 6) + turn * (0.10f + 0.05f * own(i, 7)), 1.0f), far = half * 1.05f * (1 - along), way = turn * 0.95f + kRound * own(i, 8) + along * kTurns;
        Particle fleck = middle;
        fleck.x += std::cos(way) * far;
        fleck.y += std::sin(way) * far;
        if (!is_water(fleck.x, fleck.y)) continue;
        fleck.z += 0.8f;
        fleck.size = 0.25f + 0.45f * own(i, 9);
        fleck.strength = 0.8f * std::min(along * 5, 1.0f) * std::min((1 - along) * 4, 1.0f);
        fleck.colour = fleck.last = kFoam;
        show(fleck);
    }
}

// Water that he throws up when he comes and goes: it flies, and splashes where it lands.
bool Effects::watch_zora_splash(Sight& sight) {
    const bool landed = sight.instance->sprite == splash_sprite_;
    float &before = sight.held[0], &was_high = sight.held[1];
    Particle blob = on(sight, sight.instance->x, sight.instance->y);
    const Colour colour = water_of(foot_of(sight));
    if (!landed) {
        // Balls that hang together, large and small ones, and it loses some of them on its way.
        constexpr float kSizes[] = {3.1f, 2.3f, 1.8f, 1.4f, 1.2f};
        const float steps = static_cast<float>(std::max(passed_, 1)), high = blob.z;
        float far = 1, way = static_cast<float>(sight.id % 7) + static_cast<float>(sight.age) * 0.10f;
        for (const float size : kSizes) {
            Particle ball = blob;
            ball.x += std::cos(way) * far;
            ball.z += std::sin(way) * far * kUpright;
            show(sign_of(Particle::kOrb, ball, size, 1, kBubble));
            far = far * 0.7f + 3.1f;
            way += 2.4f;
        }
        blob.shape = Particle::kStreak;
        blob.across = static_cast<float>(sight.x - sight.last_x) / steps;
        blob.up = sight.age > 0 ? (high - was_high) / steps : 0;
        blob.strength = 0.8f;
        blob.colour = blob.last = colour * 1.1f;
        was_high = high;
        if (now(sight, 2)) {
            Particle drop = blob;
            drop.x += around(0, 1.4f);
            drop.across = blob.across * 0.8f + around(0, 0.15f);
            drop.up = blob.up * 0.8f + around(0, 0.2f);
            drop.weight = 0.17f;
            drop.size = between(0.18f, 0.40f);
            drop.life = static_cast<int>(between(9, 17));
            drop.fades = 0.4f;
            add(drop, 0.8f);
        }
    } else if (before == 0) {
        before = 1;
        splash(foot_of(sight), 5);
        ring_foam(foot_of(sight), 6.2f, 30);
    }
    return false;
}

// Where it lands a ring of foam opens, falls apart into its lumps and is gone.
void Effects::ring_foam(const Particle& middle, float size, int life) {
    constexpr Colour kPale{0.62f, 0.80f, 1.22f};  // or one would count its lumps
    const int lumps = std::max(many(9), 6);
    const float begin = between(0, kRound), steps = static_cast<float>(life);
    for (int i = 0; i < lumps; i++) {
        const float way = begin + kRound * (static_cast<float>(i) + around(0, 0.25f)) / static_cast<float>(lumps), far = size * between(0.50f, 0.64f);
        Particle lump = middle;
        lump.x += std::cos(way) * far;
        lump.y += std::sin(way) * far * 0.8f;
        lump.z += 0.8f;
        lump.across = std::cos(way) * size * 0.5f / steps;
        lump.down = std::sin(way) * size * 0.4f / steps;
        lump.grows = -0.02f * size;
        add_puff(lump, size * between(0.38f, 0.62f), life - i % 6, kPale);
    }
}

bool Effects::watch_great_splash(Sight& sight) {
    if (sight.age > 0) return false;
    const Particle place = at(sight, sight.instance->x, sight.instance->y);
    splash(place, 17);
    add_foam(place, 8, 15, 5, 0.55f);
    fan_out(place, sign_of(Particle::kOrb, place, 3.0f, 1, kBubble), 26, 1);
    return false;
}

// --- Kyameron --------------------------------------------------------------------------------------------------------

// Its picture lies on the water.
Particle Effects::middle_of_water(const Sight& sight) const {
    const Pixel pixel = pixel_of(*sight.instance, 0, 0);
    return at(sight, pixel.x, pixel.y);
}

// It is water itself. Where it comes up the pool boils first, and wherever it goes drops fall from it.
bool Effects::watch_water_source(Sight& sight) {
    constexpr int kJumps = 5, kChurns = 1;  // EnemyState
    const int doing = read_whole(sight.instance->find(known_.state), 0);
    float& before = sight.held[3];
    const Particle middle = doing == kChurns ? middle_of_water(sight) : at(sight, sight.instance->x, sight.instance->y);
    const Colour colour = water_of(middle);
    if (doing == kChurns) {
        // The game draws a dark spot there out of every second pixel.
        Particle body = middle;
        body.shape = Particle::kPool;
        body.size = 8 + 0.7f * std::sin(static_cast<float>(sight.age) * 0.21f);
        body.strength = 0.01f;
        body.shades = 0.52f;
        body.under = body.z;
        show(body);
        show_whirl(middle, 10, static_cast<float>(sight.age) * 0.12f, colour);
        if (now(sight, 3)) {
            Particle place = middle;
            place.x += around(0, 6);
            place.y += around(0, 4);
            add_drops(place, 2, 3, 4, colour);
            if (chance() < 0.3f) add_foam(place, 1, 2, 2, 0.34f);
        }
        if (now(sight, 13)) add_wave(middle, 15, 34, colour, 0.36f, 0);
        before = static_cast<float>(doing);
        return false;
    }
    if (doing == kJumps) {
        if (static_cast<int>(before) != kJumps) splash(middle, 9);
        if (now(sight, 3)) add_drops(middle, 1, 5, between(4, 16), colour);
    }
    before = static_cast<float>(doing);
    return true;
}

bool Effects::watch_water_ball(Sight& sight) {
    Particle middle = middle_of(sight);
    middle.depth.row = -1;
    if (now(sight, 3)) {
        Particle drop = middle;
        drop.x += around(0, 5);
        drop.shape = Particle::kStreak;
        drop.weight = 0.12f;
        drop.size = between(0.35f, 0.65f);
        drop.life = 14;
        drop.fades = 0.2f;
        drop.colour = drop.last = water_of(middle) * 1.2f;
        add(drop, 0.7f);
    }
    if (now(sight, 9)) add_wave(foot_of(sight), 9, 22, water_of(middle), 0.26f, 0);
    return watch_enemy(sight);
}

bool Effects::watch_water_burst(Sight& sight) {
    if (sight.age > 0) return false;
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 5;
    const Colour colour = water_of(middle);
    add_flash(middle, 15, 9, {0.45f, 0.70f, 1.15f}, 0.28f);
    // Four balls of it fly to the corners of the picture, and end there as stars.
    constexpr int kBalls = 4, kTakes = 9;
    constexpr float kFrom = 7.5f, kFar = 18;
    for (int i = 0; i < kBalls; i++) {
        const float way = kRound * (static_cast<float>(i) + 0.5f) / kBalls, fast = (kFar - kFrom) / kTakes;
        const auto out = [&](float far) {
            Particle one = middle;
            one.x += std::cos(way) * far;
            one.z += std::sin(way) * far * kUpright;
            return one;
        };
        Particle ball = out(kFrom);
        ball.across = std::cos(way) * fast;
        ball.up = std::sin(way) * fast * kUpright;
        add_orb(ball, 3.7f, kTakes + 1, kBubble);
        add_star(out(kFar), 3.2f, 9, kBubble, 0, kTakes);
    }
    for (int i = many(11); i > 0; i--) {
        const float way = between(0, kRound), fast = between(0.7f, 2.0f);
        Particle drop = middle;
        drop.shape = Particle::kStreak;
        drop.across = std::cos(way) * fast;
        drop.up = std::sin(way) * fast * kUpright + 0.5f;
        drop.weight = 0.13f;
        drop.drag = 0.02f;
        drop.size = between(0.4f, 0.95f);
        drop.life = static_cast<int>(between(14, 30));
        drop.fades = 0.3f;
        drop.colour = drop.last = colour * between(1.0f, 1.4f);
        add(drop);
    }
    add_foam(middle, 5, 5, 3.4f, 0.45f);
    Particle floor = foot_of(sight);
    add_wave(floor, 16, 28, colour, 0.40f, 5);
    return false;
}

// --- Waterfalls ------------------------------------------------------------------------------------------------------

void Effects::follow_waterfalls() {
    if (waterfall_ < 0 || passed_ == 0) return;
    world_.lists.each(waterfall_, [&](Instance& fall) {
        const double wide = read_number(fall.find(known_.wide), 16), high = read_number(fall.find(known_.high), 48);
        constexpr double kBeside = 30, kBefore = 20, kFar = 70, kStep = 2;
        const double middle = fall.x + wide / 2, before = fall.y + high + kBefore;
        double foot = before - wall_behind(middle, before, true, kFar);
        while (foot < before && rooms_.height_at(middle, foot, true) > static_cast<double>(kLowerFloor) + 1) foot += kStep;
        if (fall.x + wide < camera_.x - kBeside || fall.x > camera_.x + camera_.width() + kBeside || foot < camera_.north() - kBeside || foot > camera_.south() + kBeside) return;
        Particle place;
        place.x = static_cast<float>(fall.x + wide * static_cast<double>(chance()));
        place.y = static_cast<float>(foot);
        const RoomModel* const room = rooms_.room_at(place.x, place.y + 4);
        place.depth.low = rooms_.is_low(place.x, place.y + 4);
        place.depth.tall = place.depth.low && room && room->relief.tall;
        place.depth.level = place.depth.low ? kLevelLower : kLevelUpper;
        place.depth.row = 4;
        place.z = place.depth.low ? kLowerFloor : 0;
        boil(place, static_cast<float>(wide / 24 * passed_));
    });
}

// Spray stands over the foot of a waterfall, drops jump out of it, and low foam hides the line where the falling water and the pool meet.
// `often` is how many times it is asked.
void Effects::boil(const Particle& foot, float often) {
    Particle place = foot;
    place.y += between(2, 9);
    const Colour colour = water_of(place) * 0.4f + foam_of(place) * 0.45f;  // it is full of air
    if (chance() < 0.45f * often) add_drops(place, 3, 8, between(3, 12), colour * 1.5f);
    if (chance() < 0.24f * often) {
        Particle foam = foot;
        foam.shape = Particle::kPuff;
        foam.seed = static_cast<uint8_t>(between(0, 63));
        foam.y += between(-1, 3);
        foam.z += between(0.5f, 2.5f);
        foam.across = around(0, 0.14f);
        foam.down = between(0.02f, 0.14f);
        foam.up = between(0.02f, 0.10f);
        foam.size = between(2.4f, 4.4f);
        foam.grows = 0.03f;
        foam.life = static_cast<int>(between(26, 46));
        foam.opens = 7;
        foam.fades = 0.7f;
        foam.strength = 0.42f;
        foam.colour = foam.last = colour * 1.15f;
        add(foam, 0.5f);
    }
    if (chance() < 0.14f * often) {
        Particle spray = place;
        spray.shape = Particle::kPuff;
        spray.seed = static_cast<uint8_t>(between(0, 63));
        spray.z += 4;
        spray.across = around(0, 0.12f);
        spray.down = between(0.03f, 0.20f);
        spray.up = between(0.04f, 0.17f);
        spray.wind = 0.5f;
        spray.size = between(5.5f, 10);
        spray.grows = 0.05f;
        spray.life = static_cast<int>(between(60, 100));
        spray.opens = 20;
        spray.fades = 0.7f;
        spray.strength = 0.30f;
        spray.colour = spray.last = colour;
        add(spray, 0.4f);
    }
}

}  // namespace beyond
