// Water: what falls into it, wades through it or comes out of it, and what boils at the foot of a waterfall.
#include <algorithm>
#include <cmath>
#include <iterator>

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

// Where a piece of something broken goes in, waves run out and a few drops jump up: as much as such a small thing moves. A crumb only pricks the water.
void Effects::sink(const std::vector<KeptShards::Sunk>& pieces) {
    constexpr float kCrumb = 1.6f;
    for (const KeptShards::Sunk& one : pieces) {
        Particle place;
        place.x = static_cast<float>(one.at.x), place.y = static_cast<float>(one.at.y), place.z = static_cast<float>(one.at.z);
        place.depth.low = one.is_low;
        place.depth.level = one.is_low ? kLevelLower : kLevelUpper;
        const Colour colour = water_of(place);
        const float size = 1.2f * static_cast<float>(std::cbrt(one.weight));
        const bool is_crumb = size < kCrumb;
        add_drops(place, is_crumb ? 1 : static_cast<int>(1 + size * 0.7f), size * 1.4f, size * 1.9f, colour * shown_there(place));
        add_wave(place, size * 2.6f, is_crumb ? 22 : 34, colour, is_crumb ? 0.26f : 0.60f, 0);
        if (!is_crumb) add_wave(place, size * 1.8f, 30, colour, 0.36f, 9);
    }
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

// What has been struck stands up around the place like a crown, blue and with white tips, as the game draws it. Then it leans out and sinks.
void Effects::show_crown(const Particle& middle, float size, float part, const Colour& colour) {
    constexpr int kTongues = 13;
    constexpr float kWide = kRound / kTongues;
    constexpr Colour kDeep{0.16f, 0.38f, 1.05f};
    if (part >= 1) return;
    const auto own = [](int number, int which) { return static_cast<float>(beyond::chance(number % kTongues, which, 43)); };
    const float shown = shown_there(middle), opens = part * (2 - part), rises = std::min(part * 5, 1.0f), sinks = std::clamp((part - 0.45f) / 0.55f, 0.0f, 1.0f);
    const float high = size * 1.25f * rises * (1 - sinks * sinks), foot = size * (0.42f + 0.42f * opens), out = size * (0.08f + 0.42f * opens);
    const Colour deep = (colour * 0.35f + kDeep * 0.65f) * shown, tip = kFoam * shown;
    const auto point = [&](float way, float far, float up, const Colour& of, float strength) {
        return ParticleDrawing::Piece::Point{middle.x + std::cos(way) * far, middle.y + std::sin(way) * far * 0.85f, middle.z + 0.5f + up * kUpright, of, strength * (1 - sinks * 0.6f)};
    };
    for (int i = 0; i < kTongues; i++) {
        const float way = kWide * (static_cast<float>(i) + 0.4f * own(i, 1)), next = kWide * (static_cast<float>(i + 1) + 0.4f * own(i + 1, 1));
        const float tall = high * (0.55f + 0.60f * own(i, 2)), wall = high * 0.42f, between_them = (way + next) / 2;
        const Colour half = deep * 0.5f + tip * 0.5f;
        ParticleDrawing::Piece piece;
        piece.depth = middle.depth;
        piece.covers = 0.85f;
        piece.points[0] = point(way, foot, 0, deep, 0.75f);
        piece.points[1] = point(next, foot, 0, deep, 0.75f);
        piece.points[2] = point(next, foot + out * 0.4f, wall, half, 0.80f);
        piece.points[3] = point(way, foot + out * 0.4f, wall, half, 0.80f);
        pieces_.push_back(piece);
        piece.points[0] = piece.points[3];
        piece.points[1] = piece.points[2];
        piece.points[2] = point(between_them + kWide * 0.10f, foot + out, tall, tip, 0.95f);
        piece.points[3] = point(between_them - kWide * 0.10f, foot + out, tall, tip, 0.95f);
        pieces_.push_back(piece);
    }
}

// Something thrown into a pond.
bool Effects::watch_water_splash(Sight& sight) {
    constexpr float kStands = 18, kSize = 8;  // steps, and pixels
    const Particle place = at(sight, sight.instance->x, sight.instance->y);
    if (sight.age == 0) splash(place, kSize + 1);
    show_crown(place, kSize, static_cast<float>(sight.age + 1) / kStands, water_of(place));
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
    show_whirl(middle, half, static_cast<float>(sight.age) * 0.085f, colour, true);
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

// Foam that is drawn into its middle, in arms of which none is like another, and in flecks between them. It lies on the water. A dense one is as
// white as that of the game, over a blue that turns with it, around a dark eye.
void Effects::show_whirl(const Particle& middle, float half, float turn, const Colour& colour, bool dense) {
    constexpr int kArms = 5, kParts = 10, kFlecks = 16, kSides = 16;
    constexpr float kTurns = 3.2f, kEye = 0.17f;  // radians, from its edge to its middle, and how much of it is hollow
    const float shown = shown_there(middle), covers = dense ? 0.85f : 0.6f;
    const Colour bright = (colour * (dense ? 0.10f : 0.35f) + kFoam * (dense ? 0.95f : 0.65f)) * shown;
    const auto own = [](int number, int which) { return static_cast<float>(beyond::chance(number, which, 41)); };
    const auto add_part = [&](const ParticleDrawing::Piece::Point (&points)[4], float below) {
        ParticleDrawing::Piece& piece = pieces_.emplace_back();
        std::copy(points, points + 4, piece.points);
        piece.depth = middle.depth;
        piece.depth.row += middle.y - points[0].y - below;  // it is one, whichever part of it is further to the south
        piece.covers = covers;
    };
    if (dense) {
        constexpr Colour kViolet{0.48f, 0.58f, 1.25f};
        const Colour blue = (colour * 0.15f + kViolet * 0.85f) * shown;
        const auto around_it = [&](int side, float far, float strength) {
            const float way = kRound * static_cast<float>(side) / kSides, x = middle.x + std::cos(way) * far * half, y = middle.y + std::sin(way) * far * half;
            return ParticleDrawing::Piece::Point{x, y, middle.z + 0.5f, blue, is_water(x, y) ? strength : 0};
        };
        const auto edge_at = [&](int side) { return around_it(side, 0.98f + 0.10f * std::sin(static_cast<float>(side % kSides) * 2.4f + turn), 0); };
        for (int side = 0; side < kSides; side++) {
            const auto from = around_it(side, 0.70f, 0.75f), to = around_it(side + 1, 0.70f, 0.75f);
            add_part({around_it(side, kEye, 0.85f), around_it(side + 1, kEye, 0.85f), to, from}, 0.4f);
            add_part({from, to, edge_at(side + 1), edge_at(side)}, 0.4f);
        }
        // Its eye covers whatever is there: waves begin in it, and through a shade they would be seen as grey.
        constexpr Colour kDark{0.03f, 0.06f, 0.18f};
        const auto eye_at = [&](int side, float far, float strength) {
            const float way = kRound * static_cast<float>(side) / kSides;
            return ParticleDrawing::Piece::Point{middle.x + std::cos(way) * far * half, middle.y + std::sin(way) * far * half, middle.z + 0.7f, kDark * shown, strength};
        };
        for (int side = 0; side < kSides; side++) {
            const auto from = eye_at(side, kEye, 0.96f), to = eye_at(side + 1, kEye, 0.96f);
            add_part({eye_at(side, 0, 1), eye_at(side + 1, 0, 1), to, from}, -0.4f);
            pieces_.back().covers = 1;
            add_part({from, to, eye_at(side + 1, kEye * 1.35f, 0), eye_at(side, kEye * 1.35f, 0)}, -0.4f);
            pieces_.back().covers = 1;
        }
    }
    const auto edge = [&](int arm, int part, float side) {
        const float along = static_cast<float>(part) / kParts, from = dense ? 0.86f + 0.16f * own(arm, 1) : 0.55f + 0.5f * own(arm, 1);
        const float far = half * from * (1 - along * (dense ? 1 - kEye : 0.92f)), thick = (dense ? 0.13f : 0.06f) + 0.10f * own(arm, 4);
        const float way = turn * (0.9f + 0.2f * own(arm, 2)) + kRound * (static_cast<float>(arm) + 0.7f * own(arm, 3)) / kArms + along * kTurns;
        const float wide = half * thick * std::sin(along * 3.1416f) * (0.75f + 0.25f * std::sin(along * 17 + turn)) * side;
        const float x = middle.x + std::cos(way) * (far + wide), y = middle.y + std::sin(way) * (far + wide);
        const float strength = side == 0 && is_water(x, y) ? (dense ? 0.84f : 0.46f + 0.36f * own(arm, 5)) : 0;
        return ParticleDrawing::Piece::Point{x, y, middle.z + 0.6f, bright, strength};
    };
    for (int arm = 0; arm < kArms; arm++) {
        for (int part = 0; part < kParts; part++) {
            for (const float side : {-1.0f, 1.0f}) add_part({edge(arm, part, 0), edge(arm, part, side), edge(arm, part + 1, side), edge(arm, part + 1, 0)}, 0);
        }
    }
    for (int i = 0; i < kFlecks; i++) {
        const float along = std::fmod(own(i, 6) + turn * (0.10f + 0.05f * own(i, 7)), 1.0f), far = half * 1.05f * (1 - along), way = turn * 0.95f + kRound * own(i, 8) + along * kTurns;
        Particle fleck = middle;
        fleck.x += std::cos(way) * far;
        fleck.y += std::sin(way) * far;
        if (!is_water(fleck.x, fleck.y) || (dense && far < half * kEye * 1.5f)) continue;
        fleck.z += 0.8f;
        fleck.size = 0.25f + 0.45f * own(i, 9);
        fleck.strength = 0.8f * std::min(along * 5, 1.0f) * std::min((1 - along) * 4, 1.0f);
        fleck.colour = fleck.last = kFoam;
        show(fleck);
    }
}

// As the game draws what splashes: white, and blue at its rim. It is no light and has none around it.
Particle Effects::ball_of_water(const Particle& from, float size) {
    Particle ball = sign_of(Particle::kOrb, from, size, 1, kBubble);
    ball.light = Particle::kLit;
    return ball;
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
            show(ball_of_water(ball, size));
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
        // A ring of it stands up there with a star at its top, and falls back.
        Particle ring = foot_of(sight);
        splash(ring, 5);
        ring.z += 5 * kUpright;
        add_hoop(ring, 7.6f, 11, kBubble);
        ring.z += 7 * kUpright;
        add_star(ring, 2.8f, 9, kBubble);
    }
    return false;
}

bool Effects::watch_great_splash(Sight& sight) {
    constexpr float kStands = 24;  // steps
    const Particle place = at(sight, sight.instance->x, sight.instance->y);
    if (sight.age == 0) splash(place, 11);
    show_fans(place, static_cast<float>(sight.age + 1) / kStands);
    return false;
}

// Water thrown to both sides: two fans of slanted strokes in the three blues of the game. They slide apart, and one stroke after the other goes.
void Effects::show_fans(const Particle& middle, float part) {
    constexpr int kStrokes = 27;
    constexpr Colour kColours[] = {kFoam, {0.32f, 0.68f, 1.18f}, {0.30f, 0.38f, 1.12f}};
    if (part >= 1) return;
    const auto own = [](int number, int which) { return static_cast<float>(beyond::chance(number, which, 47)); };
    const float shown = shown_there(middle), opens = std::min(0.5f + part * 4, 1.0f), apart = 5 * std::min(part * 3, 1.0f) + 26 * std::max(part - 0.5f, 0.0f);
    for (int i = 0; i < kStrokes * 2; i++) {
        const float side = i % 2 ? 1.0f : -1.0f, out = own(i, 1), leaves = std::clamp((part - 0.35f - 0.35f * own(i, 2)) * 4, 0.0f, 1.0f);
        const float way = 1.05f - 0.65f * out + 0.3f * (own(i, 3) - 0.5f), length = (4.0f + 3.0f * own(i, 4)) * opens * (1 - 0.5f * leaves);
        const float from_x = 0.5f + 10 * out + apart * (1 + 0.35f * leaves), from_up = 0.5f + 10 * own(i, 5) * opens + 5 * part * (1 - part) - 3 * leaves;
        const float thick = 0.60f + 0.35f * own(i, 6), across = std::cos(way), up = std::sin(way);
        const Colour colour = kColours[i / 2 % 3] * shown, tip = (kColours[i / 2 % 3] * 0.6f + kFoam * 0.4f) * shown;
        // `along` it, and to its left.
        const auto point = [&](float along, float left, const Colour& of, float strength) {
            const float x = from_x + across * along * length - up * left, high = from_up + up * along * length + across * left;
            return ParticleDrawing::Piece::Point{middle.x + side * x, middle.y, middle.z + high * kUpright, of, strength * (1 - leaves)};
        };
        ParticleDrawing::Piece piece;
        piece.depth = middle.depth;
        piece.covers = 0.85f;
        piece.points[0] = point(0, thick * 0.2f, colour, 0.6f);
        piece.points[1] = point(0, -thick * 0.2f, colour, 0.6f);
        piece.points[2] = point(0.75f, -thick, tip, 0.95f);
        piece.points[3] = point(0.75f, thick, tip, 0.95f);
        pieces_.push_back(piece);
        piece.points[0] = piece.points[3];
        piece.points[1] = piece.points[2];
        piece.points[2] = point(1, -thick * 0.5f, tip, 0.95f);
        piece.points[3] = point(1, thick * 0.5f, tip, 0.95f);
        pieces_.push_back(piece);
    }
}

// --- Kyameron --------------------------------------------------------------------------------------------------------

// Its picture lies on the water.
Particle Effects::middle_of_water(const Sight& sight) const {
    const Pixel pixel = pixel_of(*sight.instance, 0, 0);
    return at(sight, pixel.x, pixel.y);
}

// It is as blue as the game draws it: beside a lamp water would be as pale as what stands around it.
void Effects::show_blue(const Particle& middle, float size) {
    Particle light = middle;
    light.depth.row = 2;
    light.shape = Particle::kSoftLight;
    light.light = Particle::kShines;
    light.size = size;
    light.colour = light.last = {0.03f, 0.24f, 1.0f};
    light.strength = 0.34f * shown_there(light);
    show(light);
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
        show_whirl(middle, 10, static_cast<float>(sight.age) * 0.12f, colour, false);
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
        // The game draws the whole jump in one place: so high its body is in each of the pictures.
        constexpr float kHigh[] = {3, 8, 19, 26, 31, 33, 31, 26, 16, 4};
        Particle body = middle;
        body.z += kHigh[std::clamp(static_cast<int>(sight.picture), 0, static_cast<int>(std::size(kHigh)) - 1)] * kUpright;
        show_blue(body, 9);
        if (static_cast<int>(before) != kJumps) splash(middle, 9);
        if (now(sight, 3)) add_drops(middle, 1, 5, between(4, 16), colour);
    }
    before = static_cast<float>(doing);
    return true;
}

bool Effects::watch_water_ball(Sight& sight) {
    Particle middle = middle_of(sight);
    middle.depth.row = 1;
    polished_.push_back({before(sight, middle), sight.instance->x, sight.instance->y, 3, 5, 8});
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
    show_blue(middle, 11);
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
        ball = ball_of_water(ball, 3.7f);
        ball.grows = -0.6f * ball.size / kTakes;
        ball.life = kTakes + 1;
        add(ball, kTells);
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
        foot = std::max(foot, fall.y + high + kFallFoam / 2);
        if (fall.x + wide < camera_.west() - kBeside || fall.x > camera_.east() + kBeside || foot < camera_.north() - kBeside || foot > camera_.south() + kBeside) return;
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

// Drops leap out of the foot of a waterfall in arcs, a few of them high, and spray drifts away from it. Its foam is in the shader of the falls.
// `often` is how many times it is asked.
void Effects::boil(const Particle& foot, float often) {
    constexpr float kWeight = 0.15f;
    const Colour colour = water_of(foot) * 0.45f + foam_of(foot) * 0.55f;  // it is full of air
    if (chance() < 0.60f * often) {
        const float dice = chance(), up = std::sqrt(2 * kWeight * kUpright * (2.5f + 13 * dice * dice * dice));
        Particle drop = foot;
        drop.shape = Particle::kStreak;
        drop.y += between(0, 3);
        drop.z += between(0, 2);
        drop.across = around(0, 0.30f);
        drop.down = between(0.02f, 0.34f);
        drop.up = up;
        drop.weight = kWeight;
        drop.size = between(0.10f, 0.20f);
        drop.life = static_cast<int>(2 * up / kWeight);
        drop.fades = 0.15f;
        drop.strength = 0.75f;
        drop.colour = drop.last = colour * between(0.9f, 1.3f);
        add(drop, 0.8f);
    }
    if (chance() < 0.10f * often) {
        Particle spray = foot;
        spray.shape = Particle::kPuff;
        spray.seed = static_cast<uint8_t>(between(0, 63));
        spray.y += between(1, 6);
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
        spray.strength = 0.16f;
        spray.colour = spray.last = colour;
        add(spray, 0.4f);
    }
}

}  // namespace beyond
