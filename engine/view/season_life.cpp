#include "view/season_life.h"

#include <algorithm>
#include <cmath>

#include "view/figure_light.h"
#include "view/houses.h"
#include "view/props.h"
#include "view/wall_face.h"

namespace beyond {

namespace {

using Part = ParticleDrawing::Piece;
constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr float kBefore = 2;  // so far in front of a bush is a bee that visits it

Colour lit(const Colour& colour, const Colour& light) { return {colour.red * light.red, colour.green * light.green, colour.blue * light.blue}; }
float softly(float part) { return part * part * (3 - 2 * part); }

// How dark it is in the village, from 0 by day to 1 at night. Nobody who can fly comes out in the rain.
float dark_in(const Lighting& lighting) { return lighting.hour().dark * (1 - lighting.hour().rain); }
float bright_in(const Lighting& lighting) { return (1 - lighting.hour().dark) * (1 - lighting.hour().rain); }

void add(std::vector<Part>& pieces, const Particle::Depth& depth, float covers, const Part::Point (&points)[4]) {
    Part& piece = pieces.emplace_back();
    std::copy(std::begin(points), std::end(points), std::begin(piece.points));
    piece.covers = covers;
    piece.depth = depth;
}

bool is_near_picture(const TiltedCamera& camera, float x, float y, double beside) {
    return static_cast<double>(x) > camera.x - beside && static_cast<double>(x) < camera.x + camera.width() + beside && static_cast<double>(y) > camera.north() - beside && static_cast<double>(y) < camera.south() + beside;
}

}  // namespace

void SeasonLife::clear() {
    fireflies_.clear();
    blossoms_.clear();
    bees_.clear();
    bats_ = {};
}

void SeasonLife::enter(const RoomModel& room, const Now& now) {
    clear();
    if (!room.place.is_outdoors) return;
    if (room.season.is(Season::kSummer)) bring_fireflies(room, now), find_blossoms(room);
    if (rooms_.level().has_pumpkins()) bring_bats(room);
}

void SeasonLife::step(const Now& now) {
    clock_++;
    const RoomModel* const room = rooms_.current();
    if (!room) return;
    if (room->season.is(Season::kSummer) && room->place.is_outdoors) send_bees(now);
}

// --- Fireflies -------------------------------------------------------------------------------------------------------

// Each has a time of its own in which its light comes and goes slowly, and then it rests as long.
float SeasonLife::Firefly::light(int clock) const {
    constexpr double kShines = 0.48;
    const double every = 330 + 210 * std::fmod(static_cast<double>(own) * 17, 1.0);  // steps
    const float part = static_cast<float>(std::fmod(clock + 1000.0 * static_cast<double>(own), every) / (every * kShines));
    return part < 1 ? softly(std::min(part * 2.6f, 1.0f)) * softly(std::min((1 - part) * 1.8f, 1.0f)) : 0.0f;
}

// Beside leaves, and nowhere near water: there the glints of the night are, and nobody could tell these from them.
bool SeasonLife::is_green(const RoomModel& room, const Particle& place) const {
    constexpr int kFar = 3, kEach = 2;  // tiles, and so many from water, too. No hedge and no water is narrower than two
    const Props& props = room.props;
    const int column = static_cast<int>((static_cast<double>(place.x) - props.x) / kTile), row = static_cast<int>((static_cast<double>(place.y) - props.y) / kTile);
    bool grows = false;
    for (int down = -kFar; down <= kFar; down += kEach) {
        for (int across = -kFar; across <= kFar; across += kEach) {
            if (rooms_.has_liquid(static_cast<double>(place.x) + across * kTile, static_cast<double>(place.y) + down * kTile)) return false;
            grows = grows || props.cell(place.depth.low ? Props::kLower : Props::kUpper, column + across, row + down).matter == Matter::kLeaves;
        }
    }
    return grows;
}

// Not close to another one, nor where the game shows a sign, a price or a person. Between bushes there may be one.
bool SeasonLife::is_free(const Particle& place, const std::vector<Stand>& stands) const {
    constexpr double kFree = 30, kOfBush = 10;
    constexpr float kApart = 16;
    const auto is_near = [&](const Stand& stand) {
        return !stand.type->hero && !stand.type->falls && std::hypot(stand.middle - static_cast<double>(place.x), stand.spot.y - static_cast<double>(place.y)) < (is_bush(stand) ? kOfBush : kFree);
    };
    return std::none_of(stands.begin(), stands.end(), is_near) &&
           std::none_of(fireflies_.begin(), fireflies_.end(), [&](const Firefly& other) { return std::hypot(other.home.x - place.x, other.home.y - place.y) < kApart; });
}

// As many for every quarter of a picture, so that about ten of them shine at once wherever one is.
void SeasonLife::bring_fireflies(const RoomModel& room, const Now& now) {
    constexpr int kTries = 120;
    constexpr double kWide = 128, kHigh = 112;
    constexpr float kMany = 5;
    for (double top = room.top; top < room.bottom; top += kHigh) {
        for (double left = room.left; left < room.right; left += kWide) {
            const size_t full = fireflies_.size() + static_cast<size_t>(std::lround(kMany * now.much));
            for (int i = 0; i < kTries && fireflies_.size() < full; i++) {
                Firefly one;
                one.home.x = static_cast<float>(left + kWide * static_cast<double>(dice_.roll())), one.home.y = static_cast<float>(top + kHigh * static_cast<double>(dice_.roll()));
                one.own = dice_.roll();
                if (is_free(one.home, now.stands) && stand_on(rooms_, one.home) && is_green(room, one.home)) fireflies_.push_back(one);
            }
        }
    }
}

// They come out one after the other while it gets dark.
void SeasonLife::draw_fireflies(const Now& now, std::vector<Particle>& shown) const {
    constexpr Colour kLight{0.74f, 1.0f, 0.30f};
    constexpr float kBeforeLeaves = 10;  // the hedge over which it hovers is not in front of it
    const float dark = dark_in(now.lighting), time = static_cast<float>(clock_ % 200000);
    if (dark <= 0) return;
    for (const Firefly& one : fireflies_) {
        const float bright = std::clamp((dark - 0.7f * one.own) * 4, 0.0f, 1.0f) * one.light(clock_), own = one.own * 40;
        if (bright <= 0 || !is_near_picture(now.camera, one.home.x, one.home.y, 24)) continue;
        Particle fly = one.home;
        fly.x += 10 * std::sin(time * 0.0060f + own) + 4 * std::sin(time * 0.0137f + own * 3);
        fly.y += 7 * std::sin(time * 0.0051f + own * 2) + 3 * std::sin(time * 0.0121f + own * 5);
        fly.under = fly.z;
        fly.z += 19 + 6 * std::sin(time * 0.0083f + own * 4);  // over the hedges
        fly.age = 1, fly.life = 1000;
        fly.colour = fly.last = kLight;
        // Its own light, a soft one around it, and what of that falls on the ground
        Particle around = fly, below = fly;
        around.shape = Particle::kSoftLight, around.light = Particle::kShines, around.size = 3.0f, around.strength = 0.62f * bright;
        below.shape = Particle::kPool, below.light = Particle::kShines, below.z = below.under, below.size = 7, below.strength = 0.20f * bright;
        // Trees that reach up from the lower floor come with all that stands on the upper one (Props::kReachingUp), and so does whoever flies between them.
        if (!fly.depth.tall) fly.depth.level = around.depth.level = kLevelUpper;
        fly.depth.row = around.depth.row = fly.depth.row + kBeforeLeaves;
        fly.light = Particle::kBurns, fly.size = 0.72f, fly.strength = bright;
        shown.push_back(below), shown.push_back(around), shown.push_back(fly);
    }
}

// --- Bees ------------------------------------------------------------------------------------------------------------

bool SeasonLife::is_bush(const Stand& stand) { return stand.form && !stand.borne && stand.form->parts[0].matter == Matter::kLeaves; }

// On hedges and on trees in their tubs, wherever the game shows leaves
void SeasonLife::find_blossoms(const RoomModel& room) {
    constexpr float kSome = 0.3f;
    const Props& props = room.props;
    for (const bool low : {true, false}) {
        const Props::Plane plane = low ? Props::kLower : Props::kUpper;
        for (int i = 0; i < props.width * props.height; i++) {
            const int column = i % props.width, row = i / props.width;
            const PropCell& cell = props.cell(plane, column, row);
            if (cell.matter != Matter::kLeaves || cell.house || dice_.roll() > kSome) continue;  // a vine on a roof has none
            const double x = props.x + (column + static_cast<double>(dice_.roll())) * kTile, y = props.y + (row + static_cast<double>(dice_.roll())) * kTile;
            Spot spot;
            if (!props.find_spot(x, y, low, spot)) continue;
            // What reaches up from the lower floor comes with all that stands on the upper one (Props::kReachingUp).
            const bool reaches_up = low && !room.relief.tall && (cell.cover || props.cell(plane, column, props.foot_of(plane, column, row) - 1).cover);
            Blossom one{static_cast<float>(x), static_cast<float>(spot.y), static_cast<float>(spot.z + (spot.foot - y) * kPropRise), {}};
            one.depth.low = low, one.depth.tall = low && room.relief.tall, one.depth.level = low && !reaches_up ? kLevelLower : kLevelUpper;
            one.depth.row = static_cast<float>(spot.order) + kBefore;
            blossoms_.push_back(one);
        }
    }
}

SeasonLife::Blossom SeasonLife::blossom_of(const Stand& bush) {
    const float turn = kRound * dice_.between(0.02f, 0.48f);
    Blossom one{static_cast<float>(bush.middle) + std::cos(turn) * dice_.between(8.5f, 10.5f), static_cast<float>(bush.spot.y) - 5 + std::sin(turn) * 7.5f, static_cast<float>(bush.spot.z) + dice_.between(6, 15), {}};
    one.depth.low = bush.low, one.depth.tall = bush.tall, one.depth.level = static_cast<uint8_t>(bush.level);
    one.depth.row = static_cast<float>(std::max(bush.spot.order, bush.spot.y)) + kBefore;
    return one;
}

SeasonLife::Blossom SeasonLife::blossom_near(const Blossom& last) {
    constexpr int kTries = 40;
    constexpr float kFar = 30;
    for (int i = 0; i < kTries; i++) {
        const Blossom& other = blossoms_[static_cast<size_t>(dice_.roll() * static_cast<float>(blossoms_.size() - 1))];
        if (other.depth.level == last.depth.level && other.depth.low == last.depth.low && std::hypot(other.x - last.x, other.y - last.y) < kFar) return other;
    }
    return last;
}

// One more, where something in the picture blossoms and none of them is
void SeasonLife::send_one(const Now& now) {
    constexpr float kApart = 34;
    const auto is_free = [&](const Blossom& place) {
        return is_near_picture(now.camera, place.x, place.y, 0) && std::none_of(bees_.begin(), bees_.end(), [&](const Bee& other) { return std::hypot(other.next.x - place.x, other.next.y - place.y) < kApart; });
    };
    Bee one;
    one.own = dice_.between(0, kRound);
    for (const Stand& stand : now.stands) {
        if (!is_bush(stand) || dice_.roll() > 0.16f) continue;
        one.last = blossom_of(stand), one.bush = stand.instance;
        if (is_free(one.last)) break;
        one.bush = Bee::kScenery;
    }
    if (one.bush == Bee::kScenery) {
        if (blossoms_.empty()) return;
        one.last = blossoms_[static_cast<size_t>(dice_.roll() * static_cast<float>(blossoms_.size() - 1))];
        if (!is_free(one.last)) return;
    }
    one.next = one.last;
    bees_.push_back(one);
}

// From blossom to blossom: it hovers before one for a while, and is at the next one at once. It is gone when somebody takes its bush away.
void SeasonLife::send_bees(const Now& now) {
    constexpr size_t kMost = 6;
    constexpr int kOften = 12;
    constexpr float kStays = 62, kFlies = 24;
    const float day = bright_in(now.lighting);
    if (clock_ % kOften == 0 && bees_.size() < kMost && day > 0.6f) send_one(now);
    for (Bee& one : bees_) {
        const auto bush = std::find_if(now.stands.begin(), now.stands.end(), [&](const Stand& stand) { return stand.instance == one.bush; });
        const bool is_scenery = one.bush == Bee::kScenery, stays = day > 0.5f && is_near_picture(now.camera, one.next.x, one.next.y, 12) && (is_scenery || (bush != now.stands.end() && is_bush(*bush)));
        one.there = std::clamp(one.there + (stays ? 0.02f : -0.05f), -0.05f, 1.0f);
        if (!stays) {
            one.z += 0.5f;
            continue;
        }
        if (++one.on > kStays + kFlies) one.on = 0, one.last = one.next, one.next = is_scenery ? blossom_near(one.last) : blossom_of(*bush);
        const float part = softly(std::clamp((one.on - kStays) / kFlies, 0.0f, 1.0f)), hover = static_cast<float>(clock_ % 100000) * 0.21f, x = one.x;
        const auto between = [&](float Blossom::*way) { return one.last.*way + (one.next.*way - one.last.*way) * part; };
        one.x = between(&Blossom::x) + 0.7f * std::sin(hover + one.own), one.y = between(&Blossom::y);
        one.z = between(&Blossom::z) + 1.6f + 0.8f * std::sin(hover * 0.77f + one.own * 2) + 3 * std::sin(part * kRound / 2);
        if (std::fabs(one.x - x) > 0.12f) one.way = one.x > x ? 1.0f : -1.0f;
    }
    bees_.erase(std::remove_if(bees_.begin(), bees_.end(), [](const Bee& one) { return one.there < 0; }), bees_.end());
}

// Round, with stripes from its dark end to its dark head, and wings of which one only sees that they are there
void SeasonLife::draw_bee(const Bee& one, const Colour& light, int clock, std::vector<Part>& pieces) {
    constexpr Colour kGold{0.96f, 0.64f, 0.13f}, kDark{0.17f, 0.10f, 0.06f}, kWing{0.86f, 0.90f, 0.96f};
    constexpr float kEnds[] = {-1.45f, -0.95f, -0.40f, 0.10f, 0.65f, 1.15f}, kHigh[] = {0.05f, 0.42f, 0.64f, 0.66f, 0.56f, 0.24f};
    const float there = std::clamp(one.there, 0.0f, 1.0f);
    Particle::Depth depth = one.last.depth;
    depth.row = std::max(one.last.depth.row, one.next.depth.row) - one.y;
    const auto point = [&](float along, float up, const Colour& colour, float strength = 1) { return Part::Point{one.x + along * one.way, one.y, one.z + up * kUpright, lit(colour, light), strength * there}; };
    const float beats = clock % 2 ? 0.5f : -0.4f;
    for (int i = 0; i < 5; i++) {
        const Colour& above = i % 2 ? kGold : kDark;
        const Colour below{above.red * 0.7f, above.green * 0.6f, above.blue * 0.6f};
        add(pieces, depth, 1, {point(kEnds[i], kHigh[i], above), point(kEnds[i + 1], kHigh[i + 1], above), point(kEnds[i + 1], -kHigh[i + 1], below), point(kEnds[i], -kHigh[i], below)});
    }
    for (const float side : {-0.35f, 0.25f}) add(pieces, depth, 1, {point(0.1f, 0.5f, kWing, 0.6f), point(0.5f + side, 1.5f + beats, kWing, 0.45f), point(-0.5f + side, 1.7f + beats, kWing, 0.35f), point(-0.2f, 0.5f, kWing, 0.6f)});
}

// --- Bats ------------------------------------------------------------------------------------------------------------

// Over the house that one sees most of in a room: each of the two rooms with houses has one in the south-east, beside its square or its garden.
void SeasonLife::bring_bats(const RoomModel& room) {
    constexpr double kSeen = 0.72;
    const Props::Roof* over = nullptr;
    double least = 1e9;
    for (const Props::Roof& roof : room.props.roofs) {
        const double far = std::hypot((roof.left + roof.right) / 2 - room.left - kSeen * (room.right - room.left), (roof.back + roof.front) / 2 - room.top - kSeen * (room.bottom - room.top));
        if (far < least) least = far, over = &roof;
    }
    if (!over) return;
    constexpr double kEdge = 10, kHighOver = 15, kSouth = 0.70;  // so that they are seen over its upper half, and not over what stands behind it
    const double x = (over->left + over->right) / 2, y = over->back + kSouth * (over->front - over->back);
    Particle ground;
    ground.x = static_cast<float>(x), ground.y = static_cast<float>(over->front + kTile);
    if (!stand_on(rooms_, ground)) return;
    bats_.are_here = true, bats_.ground = ground.z;
    bats_.x = ground.x, bats_.y = static_cast<float>(y), bats_.z = ground.z + static_cast<float>((House::kWall + std::max(over->rise(x, y), 0.0)) * House::tall() + kHighOver);
    bats_.across = static_cast<float>(std::clamp((over->right - over->left) / 2 - kEdge, 14.0, 44.0)), bats_.down = static_cast<float>(std::clamp((over->front - over->back) / 4 - kEdge / 2, 4.0, 10.0));
}

// Three of them one after the other on the same way, a lying eight, and never two at the place where that crosses itself. Each of them reels a little.
SeasonLife::Bat SeasonLife::bat_at(int which) const {
    constexpr float kFast = 0.0105f, kBeats = 0.31f;
    const float time = static_cast<float>(clock_ % 400000), number = static_cast<float>(which), on = time * kFast + kRound * number / kBats, reels = time * 0.043f + number * 2.1f;
    Bat one;
    one.x = bats_.x + bats_.across * std::sin(on) + 2.5f * std::sin(reels), one.y = bats_.y + bats_.down * std::sin(2 * on) + 1.2f * std::sin(reels * 0.7f + 1);
    one.z = bats_.z + 3.0f * std::sin(on * 1.7f + number * 1.9f) + 1.6f * std::sin(reels * 1.3f);
    one.roll = -0.22f * std::cos(on) - 0.10f * std::cos(reels);
    one.beat = time * (kBeats + 0.012f * number) + number * 2.4f;
    return one;
}

// Seen from the front, as one knows them: two wings with three points each, and a small head with two ears. A wing hangs on the shoulder and bends once more at its wrist, a little later.
void SeasonLife::draw_bat(const Bat& one, const Colour& light, std::vector<Part>& pieces) {
    constexpr Colour kBody{0.16f, 0.12f, 0.17f}, kSkin{0.30f, 0.20f, 0.29f}, kFinger{0.10f, 0.07f, 0.11f}, kEye{0.98f, 0.70f, 0.26f};
    constexpr float kSize = 0.80f;
    struct Joint { float aside, up; };
    constexpr Joint kShoulder{0.9f, 1.1f}, kWrist{3.6f, 2.7f}, kTip{7.7f, 1.5f}, kFirst{6.3f, 0.2f}, kSecond{5.9f, -1.9f}, kThird{4.3f, -0.5f}, kLast{3.2f, -2.3f}, kUnder{2.0f, -0.7f}, kRoot{0.8f, -1.3f};
    const auto turned = [](const Joint& dot, const Joint& around, float angle) {
        const float aside = dot.aside - around.aside, up = dot.up - around.up;
        return Joint{around.aside + aside * std::cos(angle) - up * std::sin(angle), around.up + aside * std::sin(angle) + up * std::cos(angle)};
    };
    Particle::Depth depth;
    depth.level = kLevelHighest, depth.row = 200;  // over everything, as the sparrows are in the air
    const float inner = 0.12f + 0.50f * std::sin(one.beat), outer = 0.10f + 0.70f * std::sin(one.beat - 0.9f), bob = -0.6f * std::sin(one.beat);
    const auto put = [&](float side, const Joint (&dots)[4], const Colour& colour) {
        Part::Point points[4];
        for (int i = 0; i < 4; i++) {
            const Joint at = turned({dots[i].aside * side, dots[i].up}, {0, 0}, one.roll);
            points[i] = {one.x + at.aside * kSize, one.y, one.z + (at.up + bob) * kSize * kUpright, colour, 1};
        }
        add(pieces, depth, 1, points);
    };
    const Colour body = lit(kBody, light), skin = lit(kSkin, light), finger = lit(kFinger, light);
    for (const float side : {-1.0f, 1.0f}) {
        const Joint wrist = turned(kWrist, kShoulder, inner), under = turned(kUnder, kShoulder, inner * 0.5f);
        const auto end = [&](const Joint& dot, float part = 1) { return turned(turned(dot, kShoulder, inner), wrist, outer * part); };
        const Joint tip = end(kTip), second = end(kSecond), last = end(kLast, 0.5f);
        put(side, {wrist, tip, end(kFirst), second}, skin);
        put(side, {wrist, second, end(kThird), last}, skin);
        put(side, {wrist, last, under, kShoulder}, skin);
        put(side, {kShoulder, under, kRoot, {0, kRoot.up}}, body);
        for (const Joint& point : {tip, second, last}) put(side, {{wrist.aside, wrist.up + 0.13f}, {point.aside, point.up + 0.13f}, {point.aside, point.up - 0.13f}, {wrist.aside, wrist.up - 0.13f}}, finger);
        put(side, {kShoulder, {wrist.aside, wrist.up + 0.1f}, {wrist.aside, wrist.up - 0.35f}, {kShoulder.aside, kShoulder.up - 0.5f}}, finger);
        // One half of its body, of its head, and an ear
        put(side, {{0, 1.5f}, {1.15f, 0.9f}, {0.95f, -1.2f}, {0, -2.3f}}, body);
        put(side, {{0, 3.1f}, {0.8f, 3.1f}, {1.35f, 2.3f}, {0, 1.2f}}, body);
        put(side, {{1.35f, 2.3f}, {0.8f, 1.2f}, {0, 1.2f}, {0, 2.0f}}, body);
        put(side, {{1.42f, 2.3f}, {1.40f, 4.7f}, {0.20f, 3.0f}, {0.4f, 2.4f}}, body);
    }
    for (const float side : {-1.0f, 1.0f}) put(side, {{0.76f, 2.50f}, {0.36f, 2.42f}, {0.46f, 2.08f}, {0.74f, 2.12f}}, lit(kEye, {std::max(light.red, 0.45f), std::max(light.green, 0.45f), std::max(light.blue, 0.45f)}));
}

// ---------------------------------------------------------------------------------------------------------------------

void SeasonLife::draw(const Now& now, std::vector<Particle>& shown, std::vector<Part>& pieces) const {
    constexpr float kShade = 0.2f;
    const auto light_at = [&](float x, float y, float z) { return light_on(now.lighting, now.camera, static_cast<double>(x), static_cast<double>(y), static_cast<double>(z), kShade).on_all_sides(); };
    const Lighting::Sun& sun = now.lighting.sun();
    draw_fireflies(now, shown);
    for (const Bee& one : bees_) draw_bee(one, light_at(one.x, one.y, one.z), clock_, pieces);
    for (int i = 0; i < kBats && bats_.are_here; i++) {
        const Bat one = bat_at(i);
        if (!is_near_picture(now.camera, one.x, one.y, 60)) continue;
        draw_bat(one, light_at(one.x, one.y, one.z), pieces);
        // Only its shadow is seen on the ground, soft because it is so high.
        Particle shade;
        shade.shape = Particle::kPool;
        const float high = one.z - bats_.ground;
        shade.x = one.x + sun.fall.across * high, shade.y = one.y + sun.fall.down * high;
        if (!stand_on(rooms_, shade)) continue;
        shade.depth.row = -400;
        shade.strength = 0.01f, shade.size = 4.5f, shade.shades = 0.20f;
        shade.age = 1, shade.life = 1000;
        shown.push_back(shade);
    }
}

}  // namespace beyond
