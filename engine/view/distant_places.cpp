#include "view/distant_places.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kPi = 3.14159265f;

struct Way {
    float x, y, z;
};

// Its own numbers for every cell
class Dice {
public:
    Dice(int column, int row) : state_(static_cast<uint32_t>(column) * 0x9e3779b1u ^ static_cast<uint32_t>(row) * 0x85ebca77u ^ 0x5bd1e995u) {
        for (int i = 0; i < 4; i++) next();
    }
    float next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return static_cast<float>(state_ >> 8) / 16777216.0f;
    }
    float between(float low, float high) { return low + (high - low) * next(); }
    int whole(int low, int high) { return low + std::min(static_cast<int>(next() * static_cast<float>(high - low + 1)), high - low); }
    bool falls(float part) { return next() < part; }

private:
    uint32_t state_;
};

struct Block {
    float left, top, right, bottom, low, high;
    float middle() const { return (left + right) / 2; }
    float across() const { return right - left; }
};

// Puts simple bodies into a mesh, from their feet to their tops.
class Heap {
public:
    Heap(DistantMesh& mesh, bool fine) : mesh_(mesh), fine_(fine) {}
    bool fine() const { return fine_; }

    void box(const Block& at, const Colour& wall, const Colour& lid) {
        const Way a{at.left, at.top, at.high}, b{at.right, at.top, at.high}, c{at.right, at.bottom, at.high}, d{at.left, at.bottom, at.high};
        const auto below = [&](const Way& way) { return Way{way.x, way.y, at.low}; };
        face(a, d, below(d), below(a), {-1, 0, 0}, wall);
        face(c, b, below(b), below(c), {1, 0, 0}, wall);
        face(d, c, below(c), below(d), {0, 1, 0}, wall);
        face(a, b, c, d, {0, 0, 1}, lid);
    }
    // Over a box, with its ridge along the longer side
    void gable(const Block& at, float rises, float over, const Colour& roof, const Colour& wall) {
        const float left = at.left - over, right = at.right + over, top = at.top - over, bottom = at.bottom + over, foot = at.high - over * 0.7f, ridge = at.high + rises;
        if (at.right - at.left >= at.bottom - at.top) {
            const float middle = (top + bottom) / 2, half = (bottom - top) / 2, far = std::hypot(half, ridge - foot);
            const Way west{left, middle, ridge}, east{right, middle, ridge};
            face({at.left, at.top, at.high}, {at.left, middle, ridge - over}, {at.left, at.bottom, at.high}, {at.left, middle, at.high}, {-1, 0, 0}, wall);
            face({at.right, at.top, at.high}, {at.right, middle, ridge - over}, {at.right, at.bottom, at.high}, {at.right, middle, at.high}, {1, 0, 0}, wall);
            face({left, top, foot}, {right, top, foot}, east, west, {0, -(ridge - foot) / far, half / far}, roof);
            face(west, east, {right, bottom, foot}, {left, bottom, foot}, {0, (ridge - foot) / far, half / far}, roof);
        } else {
            const float middle = (left + right) / 2, half = (right - left) / 2, far = std::hypot(half, ridge - foot);
            const Way north{middle, top, ridge}, south{middle, bottom, ridge};
            face({at.left, at.bottom, at.high}, {middle, at.bottom, ridge - over}, {at.right, at.bottom, at.high}, {middle, at.bottom, at.high}, {0, 1, 0}, wall);
            face(north, south, {left, bottom, foot}, {left, top, foot}, {-(ridge - foot) / far, 0, half / far}, roof);
            face(south, north, {right, top, foot}, {right, bottom, foot}, {(ridge - foot) / far, 0, half / far}, roof);
        }
    }
    // Something with this many sides, which are `low` and `high` away from its middle at its foot and at its top
    void prism(float x, float y, float low, float high, float foot, float top, int sides, const Colour& colour, float turned = 0) {
        const float tall = std::max(top - foot, 0.1f), far = std::hypot(tall, low - high), up = (low - high) / far;
        const auto ring = [&](int side, float radius, float z) {
            const float turn = (static_cast<float>(side) + turned) * 2 * kPi / static_cast<float>(sides);
            return Way{x + radius * std::cos(turn), y + radius * std::sin(turn), z};
        };
        for (int side = 0; side < sides; side++) {
            const float turn = (static_cast<float>(side) + 0.5f + turned) * 2 * kPi / static_cast<float>(sides), flat = std::sqrt(1 - up * up);
            face(ring(side, high, top), ring(side + 1, high, top), ring(side + 1, low, foot), ring(side, low, foot), {std::cos(turn) * flat, std::sin(turn) * flat, up}, colour);
        }
    }
    void lid(float x, float y, float radius, float z, int sides, const Colour& colour, float turned = 0) {
        const auto at = [&](int side) {
            const float turn = (static_cast<float>(side) + turned) * 2 * kPi / static_cast<float>(sides);
            return Way{x + radius * std::cos(turn), y + radius * std::sin(turn), z};
        };
        for (int side = 0; side + 2 <= sides; side += 2) face({x, y, z}, at(side), at(side + 1), at(side + 2), {0, 0, 1}, colour);
    }
    // Round and soft, like a dune. A crown is `leafy`: its bunches stand out more or less, and so does the light on them.
    void puff(float x, float y, float foot, float radius, float tall, const Colour& colour, float turned = 0, float leafy = 0) {
        const int sides = !fine_ ? 7 : leafy > 0 ? 13 : 10;
        constexpr float kRings[][2] = {{0.80f, 0}, {1, 0.34f}, {0.80f, 0.72f}, {0.42f, 0.95f}, {0, 1.02f}};
        const auto corner = [&](int side, size_t ring) {
            const float turn = (static_cast<float>(side) + turned) * 2 * kPi / static_cast<float>(sides), wide = kRings[ring][0], high = kRings[ring][1];
            const float bunch = leafy * (Dice(side % sides + static_cast<int>(x) * 16, static_cast<int>(ring) + static_cast<int>(y) * 8).next() - 0.5f);
            const float rough = 1 + 0.10f * std::sin(turn * 3 + x) + 0.07f * std::sin(turn * 5 + y) + 0.42f * bunch, up = std::clamp(high, 0.0f, 1.0f), out = std::sqrt(1 - up * up);
            const Way place{x + radius * wide * rough * std::cos(turn), y + radius * wide * rough * std::sin(turn), foot + tall * (high + 0.14f * bunch)};
            return corner_of(place, {std::cos(turn) * out, std::sin(turn) * out, up}, colour * (0.62f + 0.38f * high + 0.55f * bunch), DistantCorner::kSoft);
        };
        for (size_t ring = 0; ring + 1 < std::size(kRings); ring++) {
            for (int side = 0; side < sides; side++) {
                for (const Corner& one : {corner(side, ring + 1), corner(side + 1, ring + 1), corner(side + 1, ring), corner(side, ring)}) mesh_.solid.push_back(one);
            }
        }
    }
    // In a wall that looks south. With a `lamp` it shines, and a little light hangs before it.
    void window(float x, float y, float z, float half, float tall, const Colour& colour, bool lamp) {
        const uint8_t kind = lamp ? DistantCorner::kShines : DistantCorner::kSolid;
        for (const Way& way : {Way{x - half, y, z + tall}, Way{x + half, y, z + tall}, Way{x + half, y, z}, Way{x - half, y, z}}) mesh_.solid.push_back(corner_of(way, {0, 1, 0}, colour, kind));
        if (lamp) glow({x, y + 1, z + tall / 2}, half * 5 + 3, colour * 0.22f);
    }
    // Light around a point, seen from the south and from above
    void glow(const Way& at, float size, const Colour& colour) {
        constexpr int kSides = 10;
        const auto rim = [&](int side) {
            const float turn = static_cast<float>(side) * 2 * kPi / kSides, across = size * std::cos(turn), up = size * std::sin(turn);
            return corner_of({at.x + across, at.y - up * 0.55f, at.z + up * 0.83f}, {0, 0, 1}, {}, DistantCorner::kShines);
        };
        for (int side = 0; side < kSides; side += 2) {
            for (const Corner& one : {corner_of(at, {0, 0, 1}, colour, DistantCorner::kShines), rim(side), rim(side + 1), rim(side + 2)}) mesh_.glow.push_back(one);
        }
    }

    // Light that falls down to the lower right
    void shaft(const Way& from, float ground, float half, const Colour& colour) {
        const float fallen = from.z - ground;
        const auto at = [&](float side, float part) { return Way{from.x + side * half + 0.30f * part * fallen, from.y + 0.20f * part * fallen, from.z - part * fallen}; };
        for (const float side : {-1.0f, 1.0f}) {
            mesh_.glow.push_back(corner_of(at(0, 0), {0, 0, 1}, colour, DistantCorner::kShines));
            mesh_.glow.push_back(corner_of(at(side, 0), {0, 0, 1}, {}, DistantCorner::kShines));
            mesh_.glow.push_back(corner_of(at(side * 1.7f, 1), {0, 0, 1}, {}, DistantCorner::kShines));
            mesh_.glow.push_back(corner_of(at(0, 1), {0, 0, 1}, colour * 0.25f, DistantCorner::kShines));
        }
    }
    // Something soft that has no edge, like a cloud. It is wider than high.
    void cloud(float x, float y, float z, float half, const Colour& colour) {
        constexpr int kSides = 10;
        const auto rim = [&](int side) {
            const float turn = static_cast<float>(side) * 2 * kPi / kSides, rough = 1 + 0.22f * std::sin(turn * 3 + x) + 0.13f * std::sin(turn * 5 + y);
            return corner_of({x + half * rough * std::cos(turn), y - 0.30f * half * rough * std::sin(turn), z + 0.24f * half * rough * std::sin(turn)}, {0, 0, 1}, {}, DistantCorner::kShines);
        };
        for (int side = 0; side < kSides; side += 2) {
            for (const Corner& one : {corner_of({x, y, z}, {0, 0, 1}, colour, DistantCorner::kShines), rim(side), rim(side + 1), rim(side + 2)}) mesh_.glow.push_back(one);
        }
    }

private:
    void face(const Way& a, const Way& b, const Way& c, const Way& d, const Way& looks, const Colour& colour) {
        for (const Way& way : {a, b, c, d}) mesh_.solid.push_back(corner_of(way, looks, colour, DistantCorner::kSolid));
    }
    static Corner corner_of(const Way& way, const Way& looks, const Colour& colour, uint8_t kind) {
        const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
        return {way.x, way.y, way.z, part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | static_cast<uint32_t>(kind) << 24, looks.x, looks.y};
    }

    DistantMesh& mesh_;
    const bool fine_;
};

// One cell of the ground
struct Plot {
    Heap& heap;
    Dice& dice;
    float x, y;       // its middle
    int column, row;
    Colour vary(const Colour& colour, float by = 0.12f) const { return colour * dice.between(1 - by, 1 + by); }
};

// --- Buildings -------------------------------------------------------------------------------------------------------

struct Masonry {
    Colour stone, roof, lamp;
    float ground;
    float towers, walls, courts;  // how many of the cells have those. The others have a house with a roof
    float pointed;                // how many towers end in a spire
    float lit;                    // how many windows have light in them
    float flat;                   // how many houses have no roof but a terrace
};
constexpr Colour kNight{0.05f, 0.06f, 0.10f};  // in a dark window
constexpr Masonry kCastleStone{{0.42f, 0.46f, 0.54f}, {0.26f, 0.32f, 0.45f}, {1.00f, 0.62f, 0.27f}, -190, 0.24f, 0.18f, 0.14f, 0.45f, 0.24f, 0.12f};
constexpr Masonry kPrisonStone{{0.42f, 0.44f, 0.40f}, {0.30f, 0.34f, 0.36f}, {0.80f, 0.66f, 0.40f}, -200, 0.20f, 0.24f, 0.10f, 0.0f, 0.10f, 0.85f};
constexpr Masonry kFortressStone{{0.42f, 0.36f, 0.56f}, {0.30f, 0.16f, 0.28f}, {0.80f, 0.26f, 0.62f}, -220, 0.52f, 0.20f, 0.12f, 0.88f, 0.26f, 0.30f};

void add_merlons(Heap& heap, const Block& at, const Colour& stone) {
    if (!heap.fine()) return;
    constexpr float kApart = 8, kWide = 4.4f, kTall = 4;
    const int many = std::max(static_cast<int>(at.across() / kApart), 1);
    const float first = at.middle() - static_cast<float>(many - 1) * kApart / 2;
    for (int i = 0; i < many; i++) {
        const float x = first + static_cast<float>(i) * kApart;
        heap.box({x - kWide / 2, at.bottom - 2.4f, x + kWide / 2, at.bottom, at.high, at.high + kTall}, stone, stone * 1.1f);
    }
}

void add_windows(Plot& plot, const Masonry& kind, const Block& wall, float half, float tall) {
    constexpr float kApart = 11, kBelowTop = 7, kStorey = 17;
    const int many = std::max(static_cast<int>((wall.across() - 8) / kApart), 1), storeys = plot.heap.fine() ? 2 : 1;
    for (int i = 0; i < many * storeys; i++) {
        const float x = wall.middle() + (static_cast<float>(i % many) - static_cast<float>(many - 1) / 2) * kApart;
        const bool lit = plot.dice.falls(kind.lit);
        if (!lit && !plot.heap.fine()) continue;
        plot.heap.window(x, wall.bottom + 0.2f, wall.high - kBelowTop - tall - static_cast<float>(i / many) * kStorey, half, tall, lit ? plot.vary(kind.lamp, 0.2f) : kNight, lit);
    }
}

void add_tower(Plot& plot, const Masonry& kind) {
    const float radius = plot.dice.between(9, 14), top = plot.dice.between(-84, -48), x = plot.x + plot.dice.between(-16, 16), y = plot.y + plot.dice.between(-6, 6);
    const Colour stone = plot.vary(kind.stone);
    plot.heap.prism(x, y, radius, radius * 0.94f, kind.ground, top - 6, 8, stone, 0.5f);
    plot.heap.prism(x, y, radius * 0.94f, radius + 2.4f, top - 6, top - 3, 8, stone * 0.7f, 0.5f);
    plot.heap.prism(x, y, radius + 2.4f, radius + 2.4f, top - 3, top, 8, stone, 0.5f);
    const bool lit = plot.dice.falls(kind.lit * 2);
    if (plot.dice.falls(kind.pointed)) {
        plot.heap.prism(x, y, radius + 3.6f, 0.2f, top - 1, std::min(top + radius * 2.4f, kDistantTop), 8, plot.vary(kind.roof), 0.5f);
    } else {
        plot.heap.lid(x, y, radius + 2.4f, top, 8, stone * 0.55f, 0.5f);
        for (int side = 0; plot.heap.fine() && side < 8; side++) {
            const float turn = (static_cast<float>(side) + 0.5f) * kPi / 4, at_x = x + (radius + 0.6f) * std::cos(turn), at_y = y + (radius + 0.6f) * std::sin(turn);
            plot.heap.box({at_x - 2.2f, at_y - 1.8f, at_x + 2.2f, at_y + 1.8f, top, top + 4.5f}, stone, stone * 1.1f);
        }
    }
    plot.heap.window(x, y + radius * 0.89f, top - 22, 1.3f, 6, lit ? kind.lamp : kNight, lit);
}

void add_masonry(Plot& plot, const Masonry& kind) {
    const float dice = plot.dice.next();
    if (dice < kind.towers) return add_tower(plot, kind);
    const Colour stone = plot.vary(kind.stone);
    if (dice < kind.towers + kind.walls) {
        const float y = plot.y + plot.dice.between(-10, 10);
        const Block wall{plot.x - kDistantWide / 2.0f - 2, y - 5, plot.x + kDistantWide / 2.0f + 2, y + 5, kind.ground, plot.dice.between(-128, -104)};
        plot.heap.box(wall, stone, stone * 0.8f);
        return add_merlons(plot.heap, wall, stone);
    }
    if (dice < kind.towers + kind.walls + kind.courts) {
        plot.heap.glow({plot.x + plot.dice.between(-20, 20), plot.y, kind.ground + 14}, 30, kind.lamp * 0.30f);
        return;
    }
    const float half = plot.dice.between(23, 33), deep = plot.dice.between(14, 20), high = plot.dice.between(-126, -82), x = plot.x + plot.dice.between(-6, 6);
    const Block house{x - half, plot.y - deep, x + half, plot.y + deep, kind.ground, high};
    if (plot.dice.falls(kind.flat)) {
        plot.heap.box(house, stone, stone * 0.62f);
        add_merlons(plot.heap, house, stone);
    } else {
        plot.heap.box(house, stone, stone * 0.5f);
        plot.heap.gable(house, plot.dice.between(13, 19), 2.5f, plot.vary(kind.roof), stone);
        const float at_x = x + half * plot.dice.between(-0.6f, 0.6f), at_y = plot.y - deep * 0.35f;
        if (plot.heap.fine()) plot.heap.box({at_x - 2.5f, at_y - 2.5f, at_x + 2.5f, at_y + 2.5f, high + 4, high + 22}, stone * 0.8f, kNight);
    }
    add_windows(plot, kind, house, 1.7f, 5.5f);
}

void add_cottage(Plot& plot) {
    constexpr float kGround = -120;
    constexpr Colour kPlaster{0.62f, 0.54f, 0.46f}, kRoof{0.52f, 0.29f, 0.25f}, kLeaf{0.26f, 0.38f, 0.22f}, kStone{0.45f, 0.42f, 0.42f};
    constexpr Masonry kLamps{kPlaster, kRoof, {1.00f, 0.66f, 0.30f}, kGround, 0, 0, 0, 0, 0.55f, 0};
    const auto tree = [&](float x, float y) {
        const float radius = plot.dice.between(9, 14), foot = kGround + plot.dice.between(8, 14);
        plot.heap.prism(x, y, 2, 1.6f, kGround, foot + 4, 5, {0.30f, 0.20f, 0.16f});
        plot.heap.puff(x, y, foot, radius, radius * 1.5f, plot.vary(kLeaf, 0.25f), plot.dice.next(), 1);
    };
    if (plot.dice.falls(0.42f)) {
        // A garden
        const int many = plot.dice.whole(2, 4);
        for (int i = 0; i < many; i++) tree(plot.x + (static_cast<float>(i) - static_cast<float>(many - 1) / 2) * 24 + plot.dice.between(-4, 4), plot.y + plot.dice.between(-16, 16));
        return;
    }
    const float half = plot.dice.between(19, 26), deep = plot.dice.between(12, 16), high = plot.dice.between(-98, -88), x = plot.x + plot.dice.between(-10, 10);
    if (plot.dice.falls(0.6f)) tree(x + (plot.dice.falls(0.5f) ? half + 13 : -half - 13), plot.y - 6);
    const Block house{x - half, plot.y - deep, x + half, plot.y + deep, kGround, high};
    plot.heap.box(house, plot.vary(kPlaster), kPlaster);
    plot.heap.gable(house, plot.dice.between(11, 15), 3, plot.vary(kRoof, 0.18f), kPlaster);
    const float at_x = x + half * (plot.dice.falls(0.5f) ? 0.5f : -0.5f);
    plot.heap.box({at_x - 2.5f, plot.y - 6, at_x + 2.5f, plot.y - 1, high + 6, high + 20}, kStone, kNight);
    add_windows(plot, kLamps, house, 2.4f, 5);
}

// --- Halls on pillars ------------------------------------------------------------------------------------------------

struct Hall {
    Colour stone, floor, fire;
    float ground, high;   // of its floor, and of the arches
    float whole;          // how many of the arches still stand
    float fires;          // how many pillars have a lamp
    float water;          // 0: the floor is dry
    float thick;          // half a pillar
    float shafts;         // how many cells have light that falls through water
};
constexpr Hall kDampHall{{0.38f, 0.41f, 0.56f}, {0.20f, 0.26f, 0.36f}, {1.00f, 0.60f, 0.26f}, -210, -62, 0.72f, 0.24f, 0, 7, 0};
constexpr Hall kCryptHall{{0.52f, 0.45f, 0.38f}, {0.24f, 0.20f, 0.19f}, {1.00f, 0.66f, 0.32f}, -180, -66, 0.62f, 0.40f, 0, 8, 0};
constexpr Hall kSewerHall{{0.36f, 0.44f, 0.52f}, {0.10f, 0.42f, 0.36f}, {0.46f, 0.92f, 0.66f}, -190, -60, 0.70f, 0.12f, 1, 8, 0};
constexpr Hall kReefHall{{0.50f, 0.66f, 0.70f}, {0.16f, 0.40f, 0.46f}, {0.42f, 0.90f, 0.92f}, -220, -58, 0.46f, 0.12f, 0.5f, 7, 0.5f};

void add_hall(Plot& plot, const Hall& kind) {
    const Colour stone = plot.vary(kind.stone, 0.08f);
    // Every row of pillars has a height of its own, and so have the arches on it.
    const float high = kind.high - 34 * Dice(0, plot.row).next(), x = plot.x - kDistantWide / 2.0f, y = plot.y, half = kind.thick;
    if (kind.water > 0) {
        for (int i = 0; i < 3; i++) {
            const float at_y = y + (static_cast<float>(i) - 1) * 20 + plot.dice.between(-5, 5), at_x = plot.x + plot.dice.between(-30, 30), wide = plot.dice.between(12, 30);
            plot.heap.glow({at_x, at_y, kind.ground}, wide, kind.floor * (0.30f * kind.water));
        }
    }
    const auto pillar = [&](float at, float top, bool whole) {
        plot.heap.prism(at, y, half + 3, half + 3, kind.ground, kind.ground + 8, 8, stone * 0.8f, 0.5f);
        plot.heap.prism(at, y, half, half * 0.92f, kind.ground + 8, top - 6, 8, stone, 0.5f);
        if (whole) plot.heap.prism(at, y, half * 0.92f, half + 3, top - 6, top, 8, stone, 0.5f);
        plot.heap.lid(at, y, whole ? half + 3 : half * 0.92f, whole ? top : top - 6, 8, stone * (whole ? 0.6f : 0.9f), 0.5f);
    };
    const bool whole = plot.dice.falls(kind.whole);
    constexpr float kArch = 30;  // from the top of a pillar to that of the wall over it
    if (!whole) {
        pillar(x, plot.dice.between(kind.ground + 30, high - kArch), false);
        if (plot.dice.falls(0.5f)) pillar(x + kDistantWide / 2.0f, plot.dice.between(kind.ground + 24, high - kArch - 20), false);
    } else {
        // Two arches, and what is left of the wall that they carry. Its top is darker than its face, as with the walls of rooms: otherwise it is a bright bar.
        constexpr int kStones = 6;
        constexpr float kWide = kDistantWide / 2.0f;
        for (int i = 0; i < 2 * kStones; i++) {
            const int at = i % kStones;
            const float left = x + kWide * static_cast<float>(i) / kStones, right = left + kWide / kStones, bend = std::sin((static_cast<float>(at) + 0.5f) / kStones * kPi);
            const float top = high - plot.dice.between(0, 5);
            if (at == 0) pillar(left, high - kArch, true);
            plot.heap.box({left, y - half, right, y + half, high - kArch + (kArch - 9) * bend, top}, plot.vary(kind.stone, 0.20f), plot.vary(kind.stone, 0.30f) * 0.34f);
            if (plot.dice.falls(kind.whole)) plot.heap.box({left, y + half - 2, right, y + half + 1, top - 4, top + 2}, stone * 0.9f, stone * 0.5f);
        }
    }
    if (plot.dice.falls(kind.fires)) {
        const float z = kind.ground + 46;
        plot.heap.window(x, y + half + 1.5f, z, 1.6f, 4, kind.fire, true);
        plot.heap.glow({x, y + half + 3, z}, 34, kind.fire * 0.26f);
        plot.heap.glow({x, y + half + 14, kind.ground}, 40, kind.fire * 0.16f);
    }
    if (kind.shafts > 0 && plot.dice.falls(kind.shafts)) plot.heap.shaft({x + plot.dice.between(10, 50), y - 24, kDistantTop}, kind.ground, plot.dice.between(9, 16), kind.fire * 0.17f);
}

// --- What has grown --------------------------------------------------------------------------------------------------

struct Rock {
    Colour stone, vein, light;
    float ground, highest;
    float veins;  // how many cells have something that glows between the rocks
    float soft;   // how many are round, like dunes
};
constexpr Rock kCavern{{0.56f, 0.40f, 0.32f}, {1.00f, 0.42f, 0.12f}, {1.00f, 0.62f, 0.28f}, -230, -52, 0.34f, 0.10f};
constexpr Rock kBurrow{{0.52f, 0.44f, 0.40f}, {0.46f, 0.40f, 0.86f}, {1.00f, 0.66f, 0.32f}, -210, -54, 0.22f, 0.18f};  // with crystals
constexpr Rock kDesert{{0.66f, 0.50f, 0.36f}, {0.90f, 0.66f, 0.36f}, {1.00f, 0.70f, 0.36f}, -190, -56, 0.06f, 0.55f};

void add_rocks(Plot& plot, const Rock& kind) {
    const int many = plot.dice.whole(1, 2);
    if (plot.dice.falls(kind.veins)) {
        // Fire in a crack, or a lamp that somebody has left there
        const float x = plot.x + plot.dice.between(-34, 34), y = plot.y - plot.dice.between(14, 26);
        if (plot.dice.falls(0.6f)) for (int i = 0; i < 3; i++) plot.heap.glow({x + static_cast<float>(i) * 15, y + plot.dice.between(-6, 6), kind.ground + 10}, 24, kind.vein * 0.34f);
        else plot.heap.glow({x, y, kind.ground + 60}, 16, kind.light * 0.5f);
    }
    for (int i = 0; i < many; i++) {
        const float radius = plot.dice.between(17, 27), x = plot.x + (static_cast<float>(i) - static_cast<float>(many - 1) / 2) * 42 + plot.dice.between(-6, 6), y = plot.y + plot.dice.between(-10, 10);
        const Colour stone = plot.vary(kind.stone, 0.16f);
        const float top = plot.dice.between(kind.ground + 40, kind.highest);
        if (plot.dice.falls(kind.soft)) {
            plot.heap.puff(x, y, kind.ground + 10, radius * 1.25f, (top - kind.ground) * 0.45f, stone, plot.dice.next());
            continue;
        }
        // It narrows in steps.
        const int steps = plot.dice.whole(2, 3), sides = plot.dice.whole(6, 8);
        const float turned = plot.dice.next();
        float foot = kind.ground, wide = radius;
        for (int step = 0; step < steps; step++) {
            const float height = kind.ground + (top - kind.ground) * static_cast<float>(step + 1) / static_cast<float>(steps), narrow = wide * plot.dice.between(0.84f, 0.92f);
            plot.heap.prism(x, y, wide, narrow, foot, height, sides, stone * (0.8f + 0.1f * static_cast<float>(step)), turned + static_cast<float>(step) * 0.3f);
            plot.heap.lid(x, y, narrow, height, sides & ~1, stone * (0.95f + 0.1f * static_cast<float>(step)), turned + static_cast<float>(step) * 0.3f);
            foot = height;
            wide = narrow * plot.dice.between(0.62f, 0.80f);
        }
    }
}

void add_crowns(Plot& plot) {
    constexpr float kGround = -190;
    constexpr Colour kLeaf{0.34f, 0.46f, 0.22f}, kStone{0.52f, 0.52f, 0.44f};
    const auto tree = [&](float x, float y, float radius, float top) { plot.heap.puff(x, y, top - radius * 1.5f, radius, radius * 1.5f, plot.vary(kLeaf, 0.28f), plot.dice.next(), 1); };
    if (plot.dice.falls(0.20f)) {
        // What is left of a stair to the gods
        float half = plot.dice.between(28, 34), foot = kGround;
        for (int step = 0; step < 4; step++, half -= 7) {
            const float top = foot + 18;
            plot.heap.box({plot.x - half, plot.y - half * 0.72f, plot.x + half, plot.y + half * 0.72f, foot, top}, plot.vary(kStone, 0.06f), kStone * 0.9f);
            foot = top;
        }
        return;
    }
    if (plot.dice.falls(0.22f)) {
        const float x = plot.x + plot.dice.between(-24, 24), top = plot.dice.between(-130, -70);
        plot.heap.prism(x, plot.y - 18, 6, 5.4f, kGround, top, 8, kStone, 0.5f);
        plot.heap.lid(x, plot.y - 18, 5.4f, top, 8, kStone * 1.1f, 0.5f);
    }
    const int many = plot.dice.whole(2, 3);
    for (int i = 0; i < many; i++) {
        tree(plot.x + (static_cast<float>(i) - static_cast<float>(many - 1) / 2) * 31 + plot.dice.between(-5, 5), plot.y + plot.dice.between(-8, 16), plot.dice.between(13, 20), plot.dice.between(-128, -76));
    }
}

void add_clouds(Plot& plot) {
    constexpr Colour kCloud{0.30f, 0.36f, 0.48f}, kRock{0.40f, 0.41f, 0.48f}, kSnow{0.86f, 0.90f, 0.98f};
    constexpr float kGround = -280;
    if (plot.dice.falls(0.26f)) {
        const float top = plot.dice.between(-110, -52), radius = plot.dice.between(26, 36), snow = top - 24, part = 0.26f, turned = plot.dice.next();
        plot.heap.prism(plot.x, plot.y, radius, radius * part, kGround, snow, 7, plot.vary(kRock), turned);
        plot.heap.prism(plot.x, plot.y, radius * part, 0.5f, snow, top, 7, kSnow, turned);
    }
    const int many = plot.dice.whole(3, 5);
    for (int i = 0; i < many; i++) {
        const float half = plot.dice.between(24, 58);
        plot.heap.cloud(plot.x + plot.dice.between(-44, 44), plot.y + plot.dice.between(-32, 32), plot.dice.between(-230, -140), half, plot.vary(kCloud, 0.3f));
    }
}

}  // namespace

Distance distance_of(int floor, bool is_house) {
    constexpr int kVillage = 6;
    if (is_house && floor == kVillage) return Distance::kVillage;
    constexpr Distance kFloors[] = {Distance::kNone, Distance::kCastle, Distance::kHalls, Distance::kPrison, Distance::kCrypts, Distance::kSewers, Distance::kCaves,
                                    Distance::kDunes, Distance::kCrowns, Distance::kReef, Distance::kCaverns, Distance::kClouds, Distance::kFortress, Distance::kNone};
    return floor >= 0 && floor < static_cast<int>(std::size(kFloors)) ? kFloors[floor] : Distance::kNone;
}

const DistantLight& light_of(Distance place) {
    static constexpr DistantLight kLights[] = {
        {{0, 0, 0}, {0, 0, 0}},
        {{0.24f, 0.33f, 0.52f}, {0.52f, 0.70f, 0.96f}},  // the castle in the storm
        {{0.22f, 0.24f, 0.42f}, {0.20f, 0.26f, 0.44f}},  // halls below it
        {{0.30f, 0.35f, 0.40f}, {0.44f, 0.52f, 0.58f}},  // the prison before the morning
        {{0.26f, 0.21f, 0.24f}, {0.24f, 0.19f, 0.18f}},  // crypts
        {{0.18f, 0.32f, 0.34f}, {0.16f, 0.34f, 0.34f}},  // sewers
        {{0.36f, 0.32f, 0.52f}, {0.98f, 0.62f, 0.38f}},  // the village at dusk
        {{0.42f, 0.30f, 0.34f}, {0.66f, 0.48f, 0.32f}},  // the desert under the ground
        {{0.26f, 0.34f, 0.28f}, {0.78f, 0.72f, 0.42f}},  // the crowns around the ruins
        {{0.16f, 0.36f, 0.44f}, {0.26f, 0.58f, 0.66f}},  // under water
        {{0.28f, 0.19f, 0.18f}, {0.32f, 0.18f, 0.12f}},  // caverns
        {{0.36f, 0.42f, 0.56f}, {0.62f, 0.72f, 0.90f}},  // above the clouds
        {{0.28f, 0.20f, 0.42f}, {0.44f, 0.36f, 0.72f}},  // the fortress in its night
        {{0.27f, 0.21f, 0.25f}, {0.26f, 0.18f, 0.16f}},  // caves near the village
    };
    return kLights[static_cast<size_t>(place)];
}

void add_distant(DistantMesh& to, Distance place, int column, int row, bool fine) {
    Heap heap(to, fine);
    Dice dice(column, row);
    Plot plot{heap, dice, (static_cast<float>(column) + 0.5f) * kDistantWide, (static_cast<float>(row) + 0.5f) * kDistantDeep, column, row};
    switch (place) {
        case Distance::kNone: return;
        case Distance::kCastle: return add_masonry(plot, kCastleStone);
        case Distance::kPrison: return add_masonry(plot, kPrisonStone);
        case Distance::kFortress: return add_masonry(plot, kFortressStone);
        case Distance::kVillage: return add_cottage(plot);
        case Distance::kHalls: return add_hall(plot, kDampHall);
        case Distance::kCrypts: return add_hall(plot, kCryptHall);
        case Distance::kSewers: return add_hall(plot, kSewerHall);
        case Distance::kReef: return add_hall(plot, kReefHall);
        case Distance::kCaverns: return add_rocks(plot, kCavern);
        case Distance::kCaves: return add_rocks(plot, kBurrow);
        case Distance::kDunes: return add_rocks(plot, kDesert);
        case Distance::kCrowns: return add_crowns(plot);
        case Distance::kClouds: return add_clouds(plot);
    }
}

}  // namespace beyond
