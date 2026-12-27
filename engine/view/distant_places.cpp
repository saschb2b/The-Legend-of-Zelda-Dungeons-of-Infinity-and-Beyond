#include "view/distant_places.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/mood.h"

namespace beyond {

namespace {

constexpr float kPi = 3.14159265f;

struct Way {
    float x = 0, y = 0, z = 0;
};
Way operator+(const Way& a, const Way& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Way operator*(const Way& way, float by) { return {way.x * by, way.y * by, way.z * by}; }

// The light there, which has nothing to do with that in the rooms: from the whole sky, and from the upper left.
struct Daylight {
    Colour sky, sun;
};
constexpr Daylight kDaylights[] = {
    {{0, 0, 0}, {0, 0, 0}},
    {{0.24f, 0.33f, 0.52f}, {0.52f, 0.70f, 0.96f}},  // the castle in the storm
    {{0.22f, 0.24f, 0.42f}, {0.20f, 0.26f, 0.44f}},  // halls below it
    {{0.30f, 0.35f, 0.40f}, {0.44f, 0.52f, 0.58f}},  // the prison before the morning
    {{0.26f, 0.21f, 0.24f}, {0.24f, 0.19f, 0.18f}},  // crypts
    {{0.21f, 0.28f, 0.40f}, {0.20f, 0.30f, 0.40f}},  // sewers
    {{0.36f, 0.32f, 0.52f}, {0.98f, 0.62f, 0.38f}},  // the village at dusk
    {{0.42f, 0.30f, 0.34f}, {0.66f, 0.48f, 0.32f}},  // the desert under the ground
    {{0.22f, 0.36f, 0.30f}, {0.60f, 0.74f, 0.46f}},  // the crowns around the ruins
    {{0.16f, 0.36f, 0.44f}, {0.26f, 0.58f, 0.66f}},  // under water
    {{0.28f, 0.19f, 0.18f}, {0.32f, 0.18f, 0.12f}},  // caverns
    {{0.36f, 0.42f, 0.56f}, {0.62f, 0.72f, 0.90f}},  // above the clouds
    {{0.28f, 0.20f, 0.42f}, {0.44f, 0.36f, 0.72f}},  // the fortress in its night
    {{0.27f, 0.21f, 0.25f}, {0.26f, 0.18f, 0.16f}},  // caves near the village
    {{0, 0, 0}, {0, 0, 0}},                          // between the stars, where only clouds are, which have their own light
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

constexpr Way kUp{0, static_cast<float>(-TiltedCamera::kCosine), static_cast<float>(TiltedCamera::kSine)};  // of the picture

// Puts patches into a mesh. A size is where half of a colour is left: its soft edge goes on from there.
class Brush {
public:
    Brush(std::vector<Corner>& corners, const Daylight& light) : corners_(corners), light_(light) {}

    // Something that stands from `low` to `high` and looks south. What is `round` gets more light on its left side.
    void stand(float x, float y, float low, float high, float half, const Colour& colour, float round = 0, Patch::Kind kind = Patch::kBlock) {
        const float edge = edge_at(high), top = std::min(high, kDistantTop - edge);
        add({x, y, (top + low) / 2}, {0, 0, 1}, half + edge, (top - low) / 2 + edge, kind, colour, round);
    }
    // Something level, seen from above
    void lie(const Way& at, float half, float deep, const Colour& colour, Patch::Kind kind = Patch::kBlock) {
        const float edge = edge_at(at.z);
        add(at, {0, -1, 0}, half + edge, deep + edge, kind, colour, 0);
    }
    // A slope that rises to the north
    void lean(const Way& foot, const Way& ridge, float half, const Colour& colour) {
        const Way rises = ridge + foot * -1;
        const float edge = edge_at(ridge.z), long_way = std::hypot(rises.y, rises.z);
        add((foot + ridge) * 0.5f, {0, rises.y / long_way, rises.z / long_way}, half + edge, long_way / 2 + edge, Patch::kBlock, colour, 0.25f);
    }
    void ball(const Way& at, float half, float tall, const Colour& colour) { add(at, kUp, half, tall, Patch::kBall, colour, 1.2f); }
    // From one place to the next, and this wide to both sides
    void band(const Way& from, const Way& to, const Way& from_side, const Way& to_side, const Colour& from_colour, const Colour& to_colour, Patch::Kind kind = Patch::kBand) {
        const float half = std::sqrt(square(to_side));
        push(to + to_side * -1, to_colour, -half, half, kind);
        push(to + to_side, to_colour, half, half, kind);
        push(from + from_side, from_colour, half, -half, kind);
        push(from + from_side * -1, from_colour, -half, -half, kind);
    }

    void glow(const Way& at, float half, float tall, const Colour& colour) { shine(at, kUp, half, tall, Patch::kGlow, colour); }
    // Light on level ground
    void pool(const Way& at, float half, const Colour& colour) { shine(at, {0, -1, 0}, half, half, Patch::kGlow, colour); }
    void lamp(const Way& at, float size, const Colour& colour) {
        glow(at, size * 6, size * 6, colour * 0.24f);
        shine(at, kUp, size, size, Patch::kLamp, colour);
    }

    // What light makes of a colour that looks there
    Colour lit(const Colour& colour, const Way& looks) const {
        const Way way = looks * (1 / std::sqrt(square(looks)));
        const float sky = 0.45f + 0.55f * std::max(way.z, 0.0f), sun = std::max(-0.55f * way.x + 0.22f * way.y + 0.806f * way.z, 0.0f);
        const Colour light = light_.sky * sky + light_.sun * sun;
        return {colour.red * light.red, colour.green * light.green, colour.blue * light.blue};
    }

private:
    static constexpr float kCorners[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};

    static float square(const Way& way) { return way.x * way.x + way.y * way.y + way.z * way.z; }
    static float edge_at(float z) { return 1.6f - 0.012f * z; }

    // Upwards on it goes `up`, which has no part to the side.
    void add(const Way& at, const Way& up, float half, float tall, Patch::Kind kind, const Colour& colour, float round) {
        for (const auto& corner : kCorners) {
            const Way looks{corner[0] * round, up.z + up.y * corner[1] * round, -up.y + up.z * corner[1] * round};
            push(at + Way{corner[0] * half, 0, 0} + up * (corner[1] * tall), lit(colour, looks), corner[0] * half, corner[1] * tall, kind);
        }
    }
    void shine(const Way& at, const Way& up, float half, float tall, Patch::Kind kind, const Colour& colour) {
        for (const auto& corner : kCorners) push(at + Way{corner[0] * half, 0, 0} + up * (corner[1] * tall), colour, corner[0] * half, corner[1] * tall, kind);
    }
    void push(const Way& way, const Colour& colour, float across, float up, Patch::Kind kind) {
        const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
        corners_.push_back({way.x, way.y, way.z, part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | static_cast<uint32_t>(kind * Patch::kStep) << 24, across, up});
    }

    std::vector<Corner>& corners_;
    const Daylight& light_;
};

// One cell of the ground
struct Plot {
    Brush& brush;
    Dice& dice;
    float x, y;       // its middle
    int column, row;
    Colour vary(const Colour& colour, float by = 0.12f) const { return colour * dice.between(1 - by, 1 + by); }
};

// --- Buildings -------------------------------------------------------------------------------------------------------

struct Masonry {
    Colour stone, roof, lamp;
    float ground, highest;
    float thick;    // half the widest tower
    float pointed;  // how many towers end in a spire
    float lit;      // how many have light in a window
};
constexpr Masonry kCastleStone{{0.44f, 0.47f, 0.54f}, {0.24f, 0.31f, 0.46f}, {1.00f, 0.62f, 0.27f}, -190, -50, 14, 0.50f, 0.42f};
constexpr Masonry kPrisonStone{{0.42f, 0.44f, 0.42f}, {0.30f, 0.34f, 0.36f}, {0.80f, 0.66f, 0.40f}, -200, -56, 16, 0.0f, 0.20f};
constexpr Masonry kFortressStone{{0.42f, 0.37f, 0.54f}, {0.28f, 0.17f, 0.30f}, {0.86f, 0.24f, 0.46f}, -220, -46, 12, 0.88f, 0.36f};

// Round, with a rim, and on it a roof or a platform
void add_tower(Plot& plot, const Masonry& kind, float x, float y, float radius, float top) {
    const Colour stone = plot.vary(kind.stone);
    plot.brush.stand(x, y, kind.ground, top, radius, stone, 0.9f);
    plot.brush.stand(x, y, top - 9, top, radius * 1.18f, stone * 1.08f, 0.9f);
    if (plot.dice.falls(kind.pointed)) {
        plot.brush.stand(x, y, top - 2, top + radius * 2.8f, radius * 1.24f, plot.vary(kind.roof), 0.8f, Patch::kPointed);
    } else {
        plot.brush.lie({x, y, top}, radius * 1.18f, radius * 1.18f, stone * 0.66f, Patch::kBall);
    }
    if (plot.dice.falls(kind.lit)) plot.brush.lamp({x + plot.dice.between(-3, 3), y + radius, top - plot.dice.between(16, 30)}, 2.6f, plot.vary(kind.lamp, 0.2f));
}

// One tower beside the next, and what stands between them is only a dark mass.
void add_masonry(Plot& plot, const Masonry& kind) {
    constexpr int kTowers = 3;
    constexpr float kApart = kDistantWide / static_cast<float>(kTowers);
    const Colour low = kind.stone * 0.62f;
    for (const float side : {-1.0f, 1.0f}) plot.brush.ball({plot.x + side * 22 + plot.dice.between(-6, 6), plot.y - 20, kind.ground + 34}, 34, 26, plot.vary(low));
    const int first = plot.dice.whole(0, kTowers - 1);
    for (int i = 0; i < kTowers; i++) {
        // Of three one is large, one small, and one is missing now and then.
        const float size = 1 - 0.24f * static_cast<float>(i);
        if (i == kTowers - 1 && plot.dice.falls(0.4f)) continue;
        const float x = plot.x + (static_cast<float>((first + i) % kTowers) - 1) * kApart + plot.dice.between(-5, 5), y = plot.y + (static_cast<float>(i) - 1) * 16 + plot.dice.between(-3, 3);
        add_tower(plot, kind, x, y, kind.thick * size * plot.dice.between(0.8f, 1.0f), kind.highest - plot.dice.between(0, 34) - 18 * static_cast<float>(i));
    }
}

void add_tree(Plot& plot, float x, float y, float radius, float top, const Colour& leaf) {
    const Colour own = plot.vary(leaf, 0.22f);
    const Way middle{x, y, top - radius * 0.95f};
    plot.brush.ball(middle + Way{0, 0, -radius * 0.25f}, radius * 1.12f, radius * 1.05f, own * 0.60f);
    // Its bunches, the last ones towards the light
    constexpr float kBunches[][3] = {{0.52f, -0.30f, 0.62f}, {-0.50f, -0.22f, 0.66f}, {0.34f, 0.30f, 0.64f}, {-0.30f, 0.40f, 0.70f}};
    for (const auto& bunch : kBunches) {
        const float across = (bunch[0] + plot.dice.between(-0.12f, 0.12f)) * radius, up = (bunch[1] + plot.dice.between(-0.12f, 0.12f)) * radius, size = bunch[2] * radius;
        plot.brush.ball(middle + Way{across, 0, 0} + kUp * up, size, size * 0.92f, own * (0.86f + 0.30f * bunch[1] - 0.12f * bunch[0]));
    }
}

void add_cottage(Plot& plot) {
    constexpr float kGround = -120;
    constexpr Colour kPlaster{0.62f, 0.54f, 0.46f}, kRoof{0.52f, 0.29f, 0.25f}, kLeaf{0.30f, 0.44f, 0.25f}, kLight{1.00f, 0.66f, 0.30f};
    const auto tree = [&](float x, float y) { add_tree(plot, x, y, plot.dice.between(10, 15), plot.dice.between(-92, -80), kLeaf); };
    if (plot.dice.falls(0.42f)) {
        // A garden
        const int many = plot.dice.whole(2, 4);
        for (int i = 0; i < many; i++) tree(plot.x + (static_cast<float>(i) - static_cast<float>(many - 1) / 2) * 22 + plot.dice.between(-4, 4), plot.y + plot.dice.between(-16, 16));
        return;
    }
    const float half = plot.dice.between(18, 25), deep = plot.dice.between(12, 16), high = plot.dice.between(-98, -90), x = plot.x + plot.dice.between(-8, 8), front = plot.y + deep;
    if (plot.dice.falls(0.6f)) tree(x + (plot.dice.falls(0.5f) ? half + 12 : -half - 12), plot.y - 6);
    plot.brush.stand(x, front, kGround, high, half, plot.vary(kPlaster));
    plot.brush.lean({x, front + 2, high - 1}, {x, plot.y, high + plot.dice.between(12, 17)}, half + 3, plot.vary(kRoof, 0.18f));
    for (const float side : {-0.5f, 0.5f}) {
        if (plot.dice.falls(0.6f)) plot.brush.lamp({x + side * half, front + 1, high - 11}, 2.8f, plot.vary(kLight, 0.2f));
    }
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

// Half a circle of stone from one pillar to the next
void add_arch(Plot& plot, float x, float y, float half, float spring, float rise, const Colour& stone) {
    constexpr int kSteps = 6;
    constexpr float kThick = 6;
    const auto at = [&](int step) { return kPi * static_cast<float>(step) / kSteps; };
    const auto out = [&](int step) { return Way{-std::cos(at(step)), 0, std::sin(at(step))}; };
    const auto way = [&](int step) { return Way{x + half * out(step).x, y, spring + rise * out(step).z}; };
    const auto tone = [&](int step) { return plot.brush.lit(stone, Way{0, 1, 0} + out(step) * 0.6f); };
    for (int step = 0; step < kSteps; step++) plot.brush.band(way(step), way(step + 1), out(step) * kThick, out(step + 1) * kThick, tone(step), tone(step + 1));
}

void add_hall(Plot& plot, const Hall& kind) {
    const Colour stone = plot.vary(kind.stone, 0.08f);
    // Every row of pillars has a height of its own, and so have the arches on it.
    const float high = kind.high - 34 * Dice(0, plot.row).next(), x = plot.x - kDistantWide / 2.0f, y = plot.y;
    for (int i = 0; kind.water > 0 && i < 3; i++) {
        const Way at{plot.x + plot.dice.between(-30, 30), y + (static_cast<float>(i) - 1) * 20 + plot.dice.between(-5, 5), kind.ground};
        plot.brush.pool(at, plot.dice.between(14, 32), kind.floor * (0.42f * kind.water));
    }
    const auto pillar = [&](float at, float top) {
        plot.brush.stand(at, y, kind.ground, top, kind.thick, stone, 0.9f);
        plot.brush.stand(at, y + 1, top - 7, top, kind.thick + 2.6f, stone * 1.1f, 0.9f);
    };
    constexpr float kArch = 30, kHalf = kDistantWide / 4.0f;  // from the top of a pillar to that of the wall over it, and half the way to the next one
    if (plot.dice.falls(kind.whole)) {
        pillar(x, high - kArch);
        pillar(plot.x, high - kArch);
        for (const float middle : {plot.x - kHalf, plot.x + kHalf}) add_arch(plot, middle, y, kHalf, high - kArch, kArch - 11, stone);
        // What is left of the wall that they carry
        plot.brush.stand(plot.x, y, high - 10, high - plot.dice.between(0, 5), kDistantWide / 2.0f + 2, stone);
    } else {
        pillar(x, plot.dice.between(kind.ground + 30, high - kArch));
        if (plot.dice.falls(0.5f)) pillar(plot.x, plot.dice.between(kind.ground + 24, high - kArch - 20));
    }
    if (plot.dice.falls(kind.fires)) {
        const float z = kind.ground + 46;
        plot.brush.lamp({x, y + kind.thick + 2, z}, 3, kind.fire);
        plot.brush.glow({x, y + kind.thick + 3, z}, 38, 38, kind.fire * 0.20f);
        plot.brush.pool({x, y + kind.thick + 14, kind.ground}, 44, kind.fire * 0.18f);
    }
    if (kind.shafts > 0 && plot.dice.falls(kind.shafts)) {
        // Light that falls down to the lower right. It begins and ends as softly as it is at its sides.
        const float fallen = kDistantTop - kind.ground, half = plot.dice.between(9, 16);
        const Way top{x + plot.dice.between(10, 50), y - 24, kDistantTop}, falls{0.30f * fallen, 0.20f * fallen, -fallen};
        constexpr float kFull = 0.35f;
        const auto wide = [&](float part) { return Way{half * (1 + 0.7f * part), 0, 0}; };
        plot.brush.band(top + falls * kFull, top, wide(kFull), wide(0), kind.fire * 0.20f, {}, Patch::kShaft);
        plot.brush.band(top + falls, top + falls * kFull, wide(1), wide(kFull), {}, kind.fire * 0.20f, Patch::kShaft);
    }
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
        if (plot.dice.falls(0.6f)) for (int i = 0; i < 3; i++) plot.brush.pool({x + static_cast<float>(i) * 15, y + plot.dice.between(-6, 6), kind.ground + 10}, 28, kind.vein * 0.42f);
        else plot.brush.lamp({x, y, kind.ground + 60}, 3, kind.light);
    }
    for (int i = 0; i < many; i++) {
        const float radius = plot.dice.between(17, 27), x = plot.x + (static_cast<float>(i) - static_cast<float>(many - 1) / 2) * 42 + plot.dice.between(-6, 6), y = plot.y + plot.dice.between(-10, 10);
        const Colour stone = plot.vary(kind.stone, 0.16f);
        const float top = plot.dice.between(kind.ground + 40, kind.highest);
        if (plot.dice.falls(kind.soft)) {
            const float tall = (top - kind.ground) * 0.32f;
            plot.brush.ball({x, y, kind.ground + 10 + tall * 0.6f}, radius * 1.4f, tall, stone * 0.8f);
            plot.brush.ball({x - radius * 0.3f, y, kind.ground + 10 + tall}, radius * 0.9f, tall * 0.6f, stone * 1.1f);
            continue;
        }
        // It narrows in steps, and none of them stands right over the one below.
        const int steps = plot.dice.whole(2, 3);
        float wide = radius, aside = 0;
        for (int step = 0; step < steps; step++) {
            const float height = kind.ground + (top - kind.ground) * static_cast<float>(step + 1) / static_cast<float>(steps);
            plot.brush.stand(x + aside, y + static_cast<float>(-step), kind.ground, height, wide * 0.94f, stone * (0.8f + 0.12f * static_cast<float>(step)), 0.9f);
            plot.brush.lie({x + aside, y, height}, wide * 0.86f, wide * 0.80f, stone * (0.9f + 0.1f * static_cast<float>(step)), Patch::kBall);
            aside += plot.dice.between(-0.22f, 0.22f) * wide;
            wide *= plot.dice.between(0.55f, 0.74f);
        }
    }
}

void add_crowns(Plot& plot) {
    constexpr float kGround = -190;
    constexpr Colour kLeaf{0.32f, 0.54f, 0.30f}, kStone{0.44f, 0.54f, 0.46f};
    if (plot.dice.falls(0.16f)) {
        // A round temple that the forest has taken back
        const Colour stone = plot.vary(kStone, 0.06f);
        const float top = plot.dice.between(-130, -104);
        plot.brush.stand(plot.x, plot.y - 12, kGround, top, 25, stone, 0.9f);
        plot.brush.ball({plot.x, plot.y - 12, top}, 27, 21, stone * 1.06f);
    }
    if (plot.dice.falls(0.22f)) plot.brush.stand(plot.x + plot.dice.between(-24, 24), plot.y - 18, kGround, plot.dice.between(-130, -70), 5.6f, kStone, 0.9f);
    const int many = plot.dice.whole(2, 3);
    for (int i = 0; i < many; i++) {
        const float x = plot.x + (static_cast<float>(i) - static_cast<float>(many - 1) / 2) * 31 + plot.dice.between(-5, 5), y = plot.y + plot.dice.between(-8, 16), radius = plot.dice.between(14, 21);
        add_tree(plot, x, y, radius, plot.dice.between(-128, -76), kLeaf);
    }
}

void add_clouds(Plot& plot) {
    constexpr Colour kCloud{0.080f, 0.098f, 0.140f}, kRock{0.34f, 0.35f, 0.42f};
    constexpr float kGround = -280;
    // Now and then a peak looks out of them.
    if (plot.dice.falls(0.26f)) plot.brush.stand(plot.x, plot.y, kGround, plot.dice.between(-130, -70), plot.dice.between(26, 36), plot.vary(kRock), 0.9f, Patch::kPointed);
    const int many = plot.dice.whole(3, 5);
    for (int i = 0; i < many; i++) {
        // Each is some round ones side by side.
        const float half = plot.dice.between(36, 64);
        const Way middle{plot.x + plot.dice.between(-44, 44), plot.y + plot.dice.between(-32, 32), plot.dice.between(-230, -140)};
        const Colour colour = plot.vary(kCloud, 0.4f);
        for (const float side : {-0.7f, 0.0f, 0.7f}) {
            const float size = half * (1.05f - 0.45f * std::fabs(side)) * plot.dice.between(0.85f, 1.15f);
            plot.brush.glow(middle + Way{side * half, 0, size * 0.15f}, size, size * 0.62f, colour);
        }
    }
}

// Below the last way of all lies nothing but stars. The smallest quality has only those of the game, and between them a few clouds of light, as the others paint theirs.
void add_star_clouds(Plot& plot) {
    constexpr Colour kViolet{0.115f, 0.060f, 0.250f}, kBlue{0.050f, 0.130f, 0.270f};
    if (!plot.dice.falls(0.42f)) return;
    const float half = plot.dice.between(56, 100), blue = plot.dice.next();
    const Way middle{plot.x + plot.dice.between(-30, 30), plot.y + plot.dice.between(-20, 20), plot.dice.between(-150, -70)};
    const Colour colour = plot.vary(kViolet * (1 - blue) + kBlue * blue, 0.3f);
    for (const float side : {-0.62f, 0.55f}) {
        const float size = half * plot.dice.between(0.70f, 1.05f);
        plot.brush.glow(middle + Way{side * half, 0, plot.dice.between(-0.3f, 0.3f) * half}, size, size * plot.dice.between(0.45f, 0.75f), colour);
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

void add_distant(std::vector<Corner>& to, Distance place, int column, int row) {
    Brush brush(to, kDaylights[static_cast<size_t>(place)]);
    Dice dice(column, row);
    Plot plot{brush, dice, (static_cast<float>(column) + 0.5f) * kDistantWide, (static_cast<float>(row) + 0.5f) * kDistantDeep, column, row};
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
        case Distance::kStars: return add_star_clouds(plot);
    }
}

}  // namespace beyond
