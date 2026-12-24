#include "view/village_life.h"

#include <algorithm>
#include <cmath>

#include "view/figure_light.h"
#include "view/wall_face.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr float kBeside = 14;  // so far beside the picture nobody sees them

using Part = ParticleDrawing::Piece;

void add_quad(std::vector<Part>& pieces, const Particle::Depth& depth, const Part::Point (&points)[4]) {
    Part& piece = pieces.emplace_back();
    std::copy(std::begin(points), std::end(points), std::begin(piece.points));
    piece.covers = 1;
    piece.depth = depth;
}

Colour lit(const Colour& colour, const Colour& light) { return {colour.red * light.red, colour.green * light.green, colour.blue * light.blue}; }

}  // namespace

void VillageLife::clear() {
    sparrows_.clear();
    fish_.clear();
}

void VillageLife::enter(const RoomModel& room, const Now& now) {
    clear();
    bring_sparrows(room, now);
    bring_fish(room);
}

void VillageLife::step(const Now& now, Particles& particles) {
    clock_++;
    smoke(now, particles);
    for (Sparrow& one : sparrows_) move(one, now);
    for (Fish& one : fish_) swim(one, now, particles);
}

bool VillageLife::is_out(const Now& now, const Particle& place) {
    const float seen = place.y - (place.z - place.under) * 0.674f;
    return place.x < static_cast<float>(now.camera.x) - kBeside || place.x > static_cast<float>(now.camera.x + now.camera.width()) + kBeside ||
           seen < static_cast<float>(now.camera.north()) - kBeside || seen > static_cast<float>(now.camera.south()) + kBeside;
}
bool VillageLife::is_quiet(const Now& now, float x, float y, float far) const { return !now.has_link || std::hypot(x - now.link_x, y - now.link_y) > far; }

// --- Smoke -----------------------------------------------------------------------------------------------------------

// Not every house has a fire, and it does not burn equally all the time.
void VillageLife::smoke(const Now& now, Particles& particles) {
    constexpr int kEvery = 13;
    constexpr double kOften = 0.6, kNearby = 60;
    if (clock_ % kEvery) return;
    rooms_.each([&](const RoomModel& room) {
        for (const Props::Chimney& chimney : room.props.chimneys) {
            const int seed = static_cast<int>(chimney.x) * 3 + static_cast<int>(chimney.y);
            if (chance(seed, 1, 271) > kOften || chimney.x < now.camera.x - kNearby || chimney.x > now.camera.x + now.camera.width() + kNearby ||
                chimney.y < now.camera.north() - kNearby || chimney.y > now.camera.south() + 2 * kNearby) continue;
            const float much = 0.65f + 0.35f * std::sin(static_cast<float>(clock_) * 0.004f + static_cast<float>(seed));
            if (dice_.roll() > now.much * much) continue;
            Particle one;
            one.shape = Particle::kPuff;
            one.seed = static_cast<uint8_t>(dice_.between(0, 63));
            one.x = static_cast<float>(chimney.x) + dice_.around(0, 0.8f);
            one.y = static_cast<float>(chimney.y);
            one.z = one.under = static_cast<float>(chimney.z);
            one.up = dice_.between(0.24f, 0.32f);
            one.across = dice_.between(0.03f, 0.08f);
            one.down = -0.02f;
            one.sways = 0.05f;
            one.wind = 0.3f;
            one.size = dice_.between(1.5f, 2.1f);
            one.grows = 0.026f;
            one.spin = dice_.around(0, 0.008f);
            one.life = static_cast<int>(dice_.between(190, 270));
            one.opens = 26;
            one.fades = 0.75f;
            one.strength = 0.36f * much;
            one.colour = {0.86f, 0.80f, 0.76f};
            one.last = {0.80f, 0.76f, 0.80f};
            one.depth.level = chimney.lower ? kLevelLower : kLevelUpper;
            one.depth.low = chimney.lower;
            one.depth.row = static_cast<float>(chimney.foot - chimney.y) + 6;  // it comes after the roof
            particles.add(one);
        }
    });
}

// --- Sparrows --------------------------------------------------------------------------------------------------------

// A few together, at one place of a room, and not in every room.
void VillageLife::bring_sparrows(const RoomModel& room, const Now& now) {
    constexpr int kTries = 60, kMost = 5;
    constexpr float kFar = 70, kApart = 6, kAround = 15;
    const float wide = static_cast<float>(room.right - room.left), high = static_cast<float>(room.bottom - room.top);
    const auto can_sit = [&](Particle& place) {
        Spot spot;
        return stand_on(rooms_, place) && !rooms_.has_liquid(place.x, place.y) && !rooms_.is_covered(place.x, place.y, place.depth.low) && is_quiet(now, place.x, place.y, kFar) &&
               !rooms_.find_spot(place.x, place.y, place.depth.low, spot);
    };
    Particle middle;
    bool found = false;
    for (int i = 0; i < kTries && !found; i++) {
        middle.x = static_cast<float>(room.left) + wide * dice_.between(0.1f, 0.9f);
        middle.y = static_cast<float>(room.top) + high * dice_.between(0.1f, 0.9f);
        found = can_sit(middle);
    }
    if (!found) return;
    const size_t count = static_cast<size_t>(dice_.between(3, kMost + 0.9f));
    for (int i = 0; i < kTries && sparrows_.size() < count; i++) {
        Sparrow one;
        one.place.x = middle.x + dice_.around(0, kAround);
        one.place.y = middle.y + dice_.around(0, kAround * 0.8f);
        if (!can_sit(one.place)) continue;
        const auto is_near = [&](const Sparrow& other) { return std::hypot(other.place.x - one.place.x, other.place.y - one.place.y) < kApart; };
        if (std::any_of(sparrows_.begin(), sparrows_.end(), is_near)) continue;
        one.home_x = one.place.x;
        one.home_y = one.place.y;
        one.way = dice_.roll() < 0.5f ? -1.0f : 1.0f;
        one.left = static_cast<int>(dice_.between(20, 140));
        one.beat = dice_.between(0, kRound);
        one.brown = dice_.between(0.86f, 1.12f);
        sparrows_.push_back(one);
    }
}

void VillageLife::fly_up(Sparrow& one, const Now& now) {
    const float away_x = one.place.x - now.link_x, away_y = one.place.y - now.link_y, far = std::max(std::hypot(away_x, away_y), 1.0f);
    const float turned = dice_.around(0, 0.5f), across = away_x / far, down = away_y / far, fast = dice_.between(1.5f, 2.1f);
    one.does = Sparrow::kFlies;
    one.across = (across * std::cos(turned) - down * std::sin(turned)) * fast;
    one.down = (across * std::sin(turned) + down * std::cos(turned)) * fast * 0.8f;
    one.up = dice_.between(0.9f, 1.3f);
    one.way = one.across < 0 ? -1.0f : 1.0f;
}

void VillageLife::move(Sparrow& one, const Now& now) {
    constexpr float kNear = 40, kCalm = 100, kWeight = 0.06f;
    Particle& place = one.place;
    one.left--;
    const bool sits = one.does == Sparrow::kPicks || one.does == Sparrow::kHops;
    // Whoever is the first takes the others along, one after the other.
    if (sits && !is_quiet(now, place.x, place.y, kNear + 14 * one.brown)) fly_up(one, now);
    switch (one.does) {
        case Sparrow::kPicks:
            one.beat += 0.05f;
            if (one.left > 0) return;
            one.does = Sparrow::kHops;
            one.way = dice_.roll() < 0.35f ? -one.way : one.way;
            one.across = one.way * dice_.between(0.20f, 0.36f);
            one.down = dice_.around(0, 0.16f);
            // Home is never far away.
            if (std::fabs(place.x - one.home_x) > 12) one.way = place.x > one.home_x ? -1.0f : 1.0f, one.across = one.way * 0.3f;
            if (std::fabs(place.y - one.home_y) > 8) one.down = place.y > one.home_y ? -0.14f : 0.14f;
            one.up = 0.42f;
            break;
        case Sparrow::kHops: {
            Particle next = place;
            next.x += one.across;
            next.y += one.down;
            if (stand_on(rooms_, next) && !rooms_.has_liquid(next.x, next.y) && next.depth.low == place.depth.low) place.x = next.x, place.y = next.y;
            place.z += one.up;
            one.up -= kWeight;
            if (place.z > place.under) return;
            place.z = place.under;
            one.up = 0.42f;
            if (dice_.roll() < 0.45f) return;  // and once more
            one.does = Sparrow::kPicks;
            one.left = static_cast<int>(dice_.between(40, 200));
            break;
        }
        case Sparrow::kFlies: {
            one.beat += 1.1f;
            place.x += one.across;
            place.y += one.down;
            place.z += one.up;
            if (one.up < 0 && place.z <= place.under) {  // back again
                place.z = place.under;
                place.x = one.home_x;
                place.y = one.home_y;
                one.does = Sparrow::kPicks;
                one.left = static_cast<int>(dice_.between(30, 120));
            } else if (one.up > 0 && is_out(now, place)) {
                one.does = Sparrow::kAway;
                one.left = static_cast<int>(dice_.between(700, 1500));
            }
            break;
        }
        case Sparrow::kAway: {
            if (one.left > 0 || !is_quiet(now, one.home_x, one.home_y, kCalm)) return;
            // From beside the picture, on the shorter way
            const float left = static_cast<float>(now.camera.x) - kBeside, right = static_cast<float>(now.camera.x + now.camera.width()) + kBeside;
            const bool from_west = one.home_x - left < right - one.home_x;
            const float fast = dice_.between(1.1f, 1.5f), steps = std::max(from_west ? one.home_x - left : right - one.home_x, 60.0f) / fast;
            one.across = from_west ? fast : -fast;
            one.down = dice_.around(0, 0.2f);
            one.up = -dice_.between(0.35f, 0.55f);
            place.x = one.home_x - one.across * steps;
            place.y = one.home_y - one.down * steps;
            place.z = place.under - one.up * steps;
            one.way = one.across < 0 ? -1.0f : 1.0f;
            one.does = Sparrow::kFlies;
            break;
        }
    }
}

// Seen from its side: round, brown above and pale below, with a dark cap, a wing and a short tail.
void VillageLife::draw_sparrow(const Sparrow& one, const Colour& light, std::vector<Part>& pieces) {
    constexpr Colour kBack{0.46f, 0.31f, 0.18f}, kBelly{0.78f, 0.68f, 0.54f}, kCap{0.36f, 0.22f, 0.13f}, kWing{0.30f, 0.20f, 0.12f}, kDark{0.10f, 0.08f, 0.07f};
    const bool flies = one.does == Sparrow::kFlies;
    // It bends down to pick, two or three times, and looks up again.
    const float bow = one.does == Sparrow::kPicks ? std::max(std::sin(one.beat) - 0.35f, 0.0f) * (0.5f + 0.5f * std::sin(one.beat * 9)) : 0.0f;
    const Particle& place = one.place;
    // In the air it is over everything.
    Particle::Depth depth = place.depth;
    if (flies) depth.level = kLevelHighest, depth.row = 200;
    const auto point = [&](float along, float up, const Colour& colour) {
        const float turned = along * std::cos(bow * 0.7f) + (up - 1) * std::sin(bow * 0.7f), risen = 1 + (up - 1) * std::cos(bow * 0.7f) - along * std::sin(bow * 0.7f);
        return Part::Point{place.x + turned * one.way, place.y, place.z + risen * kUpright * 0.829f, lit(colour * one.brown, light), 1};
    };
    const auto ball = [&](float along, float up, float wide, float high, const Colour& above, const Colour& below) {
        constexpr int kSides = 8;
        Part::Point around[kSides];
        for (int i = 0; i < kSides; i++) {
            const float angle = kRound * (static_cast<float>(i) + 0.5f) / kSides, rise = std::sin(angle);
            around[i] = point(along + std::cos(angle) * wide, up + rise * high, rise > 0.3f ? above : rise < -0.3f ? below : (above + below) * 0.5f);
        }
        for (int i = 1; i + 2 < kSides; i += 2) add_quad(pieces, depth, {around[0], around[i], around[i + 1], around[i + 2]});
    };
    const auto quad = [&](const Part::Point& a, const Part::Point& b, const Part::Point& c, const Part::Point& d) { add_quad(pieces, depth, {a, b, c, d}); };
    if (!flies) {
        quad(point(0.15f, 0.7f, kDark), point(0.40f, 0.7f, kDark), point(0.45f, 0, kDark), point(0.25f, 0, kDark));
        quad(point(-0.45f, 0.7f, kDark), point(-0.20f, 0.7f, kDark), point(-0.15f, 0, kDark), point(-0.35f, 0, kDark));
    }
    const float beats = std::sin(one.beat);
    if (flies) quad(point(-0.7f, 1.6f, kWing), point(0.8f, 1.7f, kWing), point(0.3f, 1.6f + 2.4f * beats, kBack), point(-1.1f, 1.6f + 2.0f * beats, kBack));
    quad(point(-1.2f, 1.7f, kWing), point(-1.1f, 1.0f, kWing), point(-3.0f, flies ? 1.3f : 0.9f, kDark), point(-3.0f, flies ? 1.7f : 1.5f, kWing));
    ball(0, 1.35f, 1.55f, 0.95f, kBack, kBelly);
    if (flies) quad(point(-0.9f, 1.4f, kWing), point(0.9f, 1.5f, kBack), point(0.1f, 1.4f + 3.0f * beats, kBack), point(-1.5f, 1.4f + 2.5f * beats, kWing));
    else quad(point(0.7f, 1.8f, kBack), point(0.4f, 1.0f, kWing), point(-1.9f, 1.05f, kWing), point(-1.0f, 1.9f, kWing));
    quad(point(1.9f, 2.55f, kDark), point(1.9f, 2.25f, kDark), point(2.75f, 2.25f, kDark), point(2.75f, 2.35f, kDark));
    ball(1.35f, 2.45f, 0.85f, 0.80f, kCap, kBelly);
    quad(point(1.55f, 2.70f, kDark), point(1.55f, 2.45f, kDark), point(1.80f, 2.45f, kDark), point(1.80f, 2.70f, kDark));
}

// --- Fish ------------------------------------------------------------------------------------------------------------

bool VillageLife::is_water(float x, float y) const { return rooms_.has_liquid(static_cast<double>(x), static_cast<double>(y)); }

void VillageLife::bring_fish(const RoomModel& room) {
    constexpr int kTries = 160;
    constexpr size_t kMost = 4;
    constexpr float kInside = 7;
    const float wide = static_cast<float>(room.right - room.left), high = static_cast<float>(room.bottom - room.top);
    for (int i = 0; i < kTries && fish_.size() < kMost; i++) {
        Particle place;
        place.x = static_cast<float>(room.left) + wide * dice_.roll();
        place.y = static_cast<float>(room.top) + high * dice_.roll();
        if (!is_water(place.x, place.y) || !is_water(place.x - kInside, place.y) || !is_water(place.x + kInside, place.y) || !is_water(place.x, place.y - kInside) ||
            !is_water(place.x, place.y + kInside) || !stand_on(rooms_, place)) continue;
        Fish one;
        one.x = place.x;
        one.y = place.y;
        one.z = place.z + 0.5f;
        one.depth = place.depth;
        one.depth.row = -400;  // the lowest of all that lies there
        one.way = one.wish = dice_.between(0, kRound);
        one.size = dice_.between(0.8f, 1.25f);
        one.beat = dice_.between(0, kRound);
        fish_.push_back(one);
    }
}

// It stands in the water for a while, swims on, and turns before the shore. Whoever wades towards it only sees it leave.
void VillageLife::swim(Fish& one, const Now& now, Particles& particles) {
    constexpr float kNear = 34, kAhead = 9;
    if (one.flees > 0) one.flees--;
    if (one.flees < 10 && !is_quiet(now, one.x, one.y, kNear)) {
        one.wish = std::atan2(one.y - now.link_y, one.x - now.link_x) + dice_.around(0, 0.5f);
        one.flees = 50;
    }
    const bool is_free = is_water(one.x + std::cos(one.way) * kAhead, one.y + std::sin(one.way) * kAhead);
    if (!is_free) one.wish = one.way + (one.size > 1 ? 1.2f : -1.2f);
    else if (dice_.roll() < 0.008f) one.wish = one.way + dice_.around(0, 1.1f);
    one.way += std::remainder(one.wish - one.way, kRound) * (one.flees ? 0.16f : 0.05f);
    const float rests = std::max(std::sin(static_cast<float>(clock_) * 0.007f + one.size * 40), 0.0f), wish = one.flees ? 1.25f : 0.05f + 0.22f * rests;
    one.fast += (wish - one.fast) * (one.flees ? 0.25f : 0.03f);
    one.beat += 0.08f + 0.36f * one.fast;
    const float x = one.x + std::cos(one.way) * one.fast, y = one.y + std::sin(one.way) * one.fast * 0.8f;
    if (is_water(x + std::cos(one.way) * 4, y + std::sin(one.way) * 4)) one.x = x, one.y = y;
    // Now and then one of them takes a fly from the surface.
    if (one.flees || dice_.roll() > 0.0007f * now.much) return;
    for (int i = 0; i < 2; i++) {
        Particle ring;
        ring.shape = Particle::kRing;
        ring.seed = Particle::kWave;
        ring.x = one.x + std::cos(one.way) * 3;
        ring.y = one.y + std::sin(one.way) * 3;
        ring.z = ring.under = one.z;
        ring.depth = one.depth;
        ring.depth.row = 0;
        ring.age = -i * 11;
        ring.size = 7.5f;
        ring.life = 58;
        ring.fades = 0.85f;
        ring.strength = 0.34f;
        ring.colour = ring.last = {0.90f, 0.88f, 0.80f};
        particles.add(ring);
    }
}

// Only its back, dark and soft in the water. It bends from its head to its tail.
void VillageLife::draw_fish(const Fish& one, std::vector<Part>& pieces) {
    constexpr float kDark = 0.42f;
    constexpr Colour kBack{0.035f, 0.050f, 0.055f};
    struct Rib { float along, wide, dark; };
    constexpr Rib kRibs[] = {{4.2f, 0.25f, 0.5f}, {2.8f, 1.00f, 1.0f}, {0.6f, 1.15f, 1.0f}, {-1.8f, 0.65f, 0.9f}, {-3.4f, 0.22f, 0.8f}, {-5.2f, 1.05f, 0.25f}};
    const float ahead_x = std::cos(one.way), ahead_y = std::sin(one.way);
    const auto point = [&](const Rib& rib, float side) {
        const float bends = std::sin(one.beat - rib.along * -0.42f) * (0.16f + 0.10f * (4.2f - rib.along)) * 0.75f, aside = bends + side * rib.wide;
        return Part::Point{one.x + (ahead_x * rib.along - ahead_y * aside) * one.size, one.y + (ahead_y * rib.along + ahead_x * aside) * one.size, one.z, kBack, side == 0 ? rib.dark * kDark : 0};
    };
    for (size_t i = 0; i + 1 < std::size(kRibs); i++) {
        for (const float side : {-1.0f, 1.0f}) add_quad(pieces, one.depth, {point(kRibs[i], 0), point(kRibs[i], side), point(kRibs[i + 1], side), point(kRibs[i + 1], 0)});
    }
}

// --- In the picture --------------------------------------------------------------------------------------------------

void VillageLife::draw(const Now& now, std::vector<Particle>& shown, std::vector<Part>& pieces) const {
    constexpr float kShade = 0.2f;
    for (const Fish& one : fish_) draw_fish(one, pieces);
    for (const Sparrow& one : sparrows_) {
        if (one.does == Sparrow::kAway) continue;
        const Particle& place = one.place;
        draw_sparrow(one, light_on(now.lighting, now.camera, static_cast<double>(place.x), static_cast<double>(place.y), static_cast<double>(place.z), kShade).on_all_sides(), pieces);
        Particle shade = place;  // of which only the shadow is seen
        shade.shape = Particle::kPool;
        shade.z = place.under;
        shade.strength = 0.01f;
        shade.size = 2.2f + 0.02f * (place.z - place.under);
        shade.shades = 0.40f * std::max(1 - (place.z - place.under) / 60, 0.0f);
        shade.age = 1;
        shade.life = 1000;
        shown.push_back(shade);
    }
}

}  // namespace beyond
