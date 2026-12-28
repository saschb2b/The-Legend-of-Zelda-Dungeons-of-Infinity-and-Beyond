// A floor that carries light: calm stones of one plane in large fields of tone, smooth where one walks, and damp where rain comes in
// (view/ground_styles.h, view/ground_looks.h, view/ground_rain.h, view/ground_use.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "ground_room.h"
#include "system_checks.h"
#include "view/doorways.h"
#include "view/ground_cloth.h"
#include "view/ground_rain.h"
#include "view/ground_use.h"

using namespace beyond;

namespace {

constexpr int kSide = 40;  // tiles of the room

// Dark and light slates in turn, corner to corner, and in each dark one a strip of the light ones
const TilePictures& slates() {
    static const TilePictures sheet = draw_sheet([](int x, int y) {
        const int far = std::abs(x % kPattern - kTile) + std::abs(y % kPattern - kTile);
        return far < kTile && far != kTile - 3 ? 0x5a737au : 0x6b848bu;
    });
    return sheet;
}
Room hall() {
    Room room(kSide, kSide);
    room.lay(Map::kFloor, 1, 1, kSide - 2, kSide - 2, 42, 4);
    return room;
}

class Mean {
public:
    void add(double value) { sum_ += value, squares_ += value * value, count_++; }
    double mean() const { return sum_ / count_; }
    double loud() const { return std::sqrt(std::max(squares_ / count_ - mean() * mean(), 0.0)) / mean(); }  // how far they lie apart, of their mean
    int count() const { return count_; }

private:
    double sum_ = 0, squares_ = 0;
    int count_ = 0;
};

double bright_of(const uint8_t* pixel) { return 0.30 * pixel[0] + 0.59 * pixel[1] + 0.11 * pixel[2]; }
double bright_at(const Painted& floor, int x, int y) { return bright_of(&floor.picture.rgba[static_cast<size_t>(y * floor.picture.width + x) * 4]); }
const uint8_t* texel_at(const Painted& floor, float x, float y) {
    const int fine = floor.skin.width / floor.plan.width();
    return &floor.skin.rgba[static_cast<size_t>(static_cast<int>(y * static_cast<float>(fine)) * floor.skin.width + static_cast<int>(x * static_cast<float>(fine))) * 4];
}
double texel_bright(const Painted& floor, float x, float y) { return bright_at(floor, static_cast<int>(x), static_cast<int>(y)) * texel_at(floor, x, y)[3]; }

// The strip in the dark slates is of the same stone as the light ones, and lies flush.
void test_strip() {
    const Painted floor = paint(hall().read(false, true, slates()));
    const float ring = style_of(Style::kCastle).shape.ring;
    Mean strips[4], light, dark, heights[2];
    for (const Slab& slab : lay_slabs(floor.plan)) {
        if (slab.count == 0 || slab.left < 24 || slab.top < 24 || slab.right > (kSide - 3) * kTile || slab.bottom > (kSide - 3) * kTile) continue;
        for (float y = slab.top; y < slab.bottom; y += 0.33f) {
            for (float x = slab.left; x < slab.right; x += 0.33f) {
                float in = 100;
                for (int i = 0; i < slab.count; i++) in = std::min(in, slab.sides[i].at(x, y));
                if (in < ring - 0.8f || (in > ring - 0.6f && in < ring - 0.2f) || (in > ring + 0.2f && in < ring + 0.6f)) continue;
                const bool is_strip = std::fabs(in - ring) <= 0.2f;
                if (!slab.is_dark) light.add(texel_bright(floor, x, y));
                else if (is_strip) strips[(x > slab.x) + 2 * (y > slab.y)].add(texel_bright(floor, x, y));
                else dark.add(texel_bright(floor, x, y));
                if (slab.is_dark) heights[is_strip].add(texel_at(floor, x, y)[2]);
            }
        }
    }
    double least = 1e9, most = 0;
    for (const Mean& side : strips) least = std::min(least, side.mean()), most = std::max(most, side.mean());
    check(most < 1.04 * least, "the strip is alike on all four sides: " + std::to_string(most / least));
    check(most < 1.03 * light.mean() && least > 1.08 * dark.mean(), "it is no brighter than a light slate, " + std::to_string(most / light.mean()) + ", and seen in a dark one, " + std::to_string(least / dark.mean()));
    check(std::fabs(heights[1].mean() - heights[0].mean()) < 1, "and nobody stumbles over it: " + std::to_string(heights[1].mean() - heights[0].mean()));
}

// Its pattern is no louder than the drawing's. What one sees first are fields that are larger than any stone, and that it is darker along its walls.
void test_fields() {
    const Painted floor = paint(hall().read(false, true, slates()));
    constexpr int kFrom = 8 * kTile, kTo = (kSide - 8) * kTile, kAcross = (kTo - kFrom) / kPattern;
    Mean ours, drawn, blocks, along, inside;
    std::vector<double> means;
    for (int at = 0; at < square_of(kAcross); at++) {
        Mean block;
        for (int i = 0; i < square_of(kPattern); i++) {
            const int x = kFrom + at % kAcross * kPattern + i % kPattern, y = kFrom + at / kAcross * kPattern + i / kPattern;
            const uint32_t colour = floor.plan.drawn[static_cast<size_t>(y * floor.plan.width() + x)];
            const uint8_t was[] = {static_cast<uint8_t>(colour), static_cast<uint8_t>(colour >> 8), static_cast<uint8_t>(colour >> 16)};
            ours.add(bright_at(floor, x, y)), drawn.add(bright_of(was)), block.add(bright_at(floor, x, y));
        }
        means.push_back(block.mean()), blocks.add(block.mean());
    }
    check(ours.loud() < 1.15 * drawn.loud(), "slates are as calm as their drawing: " + std::to_string(ours.loud()) + " and " + std::to_string(drawn.loud()));
    double near = 0, far = 0;
    int count = 0;
    for (int at = 0; at < square_of(kAcross); at++) {
        if (at % kAcross + 5 >= kAcross) continue;
        const size_t here = static_cast<size_t>(at);
        near += std::fabs(means[here] - means[here + 1]), far += std::fabs(means[here] - means[here + 5]), count++;
    }
    check(blocks.loud() > 0.02 && far > 1.3 * near, "they lie in fields of many stones: " + std::to_string(blocks.loud()) + ", " + std::to_string(far / near));
    for (int at = 0; at < kSide * kTile / 4; at++) {
        for (int y = 2 * kTile; y < 4 * kTile; y++) along.add(bright_at(floor, kSide * 3 + at, y)), inside.add(bright_at(floor, kSide * 3 + at, y + kSide * kTile / 2 - 3 * kTile));
    }
    check(along.mean() < 0.95 * inside.mean(), "which are darker along a wall: " + std::to_string(along.mean() / inside.mean()));
}

// Feet have made it smooth where one walks: from door to door, and to a chest. Along the walls it stays dull.
void test_feet() {
    Room room = hall();
    Doorway west;
    west.door.across = 1;
    west.row = kSide / 2 - 2;
    room.cells.doorways.push_back(west);
    RoomTiles tiles = room.tiles();
    const auto read = [&] { return read_ground(Sheet(), slates(), tiles, room.cells, true, 7); };
    const GroundPlan without = read();
    constexpr float kX = kSide * kTile / 2.0f, kY = 5 * kTile;
    tiles.chests.push_back({kX - kTile, kY - 2 * kTile, kX + kTile, kY});
    const GroundPlan with = read();
    const auto walked = [&](const GroundPlan& plan, float y) {
        const GroundUse use(plan);
        return use.walked()[use.node(kX, y)];
    };
    check(without.goals.empty() && with.goals.size() == 1, "a chest is a place to which one goes");
    check(walked(with, kY + kTile) > 0.4f && walked(without, kY + kTile) < 0.1f, "a worn way leads there: " + std::to_string(walked(with, kY + kTile)) + ", without it " + std::to_string(walked(without, kY + kTile)));
    // Where somebody lives it is only a trace, and where several of these ways meet no more than one.
    const auto beside_door = [&](const GroundPlan& plan) {
        const GroundUse use(plan);
        float most = 0;
        for (int row = 0; row < kSide; row++) most = std::max(most, use.walked()[use.node(4 * kTile, static_cast<float>(row * kTile))]);
        return most;
    };
    GroundPlan home = without;
    home.goals = {{with.goals[0].tile, 0.2f}};
    const float once = beside_door(home);
    home.goals.push_back({with.goals[0].tile + home.columns * 8, 0.2f});
    check(beside_door(with) > 0.9f && once > 0.1f && once < 0.25f && beside_door(home) < 1.2f * once,
          "a quiet way is a trace: " + std::to_string(once) + ", and with another one " + std::to_string(beside_door(home)) + ", against " + std::to_string(beside_door(with)));
    tiles.chests[0] = {kX - kTile, -kTile, kX + kTile, kTile - 1.0f};
    check(read().goals.empty(), "but not into a wall");
    Room cellar(kSide, kSide);
    cellar.lay(Map::kFloor, 1, 1, kSide - 2, kSide - 2, 42, 10);
    RoomTiles below = cellar.tiles();
    below.chests.push_back({kX - kTile, kY - 2 * kTile, kX + kTile, kY});
    check(read_ground(Sheet(), slates(), below, cellar.cells, true, 7).goals.size() == 1, "and on every other floor, too");

    const Painted floor = paint(with);
    Mean open, along;
    for (float at = 100; at < 220; at += 0.7f) open.add(texel_at(floor, at, 200)[0]), along.add(texel_at(floor, at, 1.6f * kTile)[0]);
    check(open.mean() > along.mean() + 25, "stone that nobody walks on is dull: " + std::to_string(along.mean()) + ", in the middle " + std::to_string(open.mean()));
    const Style& slate = style_of(Style::kCastle);
    check(slate.carries.things > 0.2f && slate.carries.things <= 0.45f && with.carries.things == slate.carries.things && style_of(Style::kCloths).carries.things == 0,
          "and what stands on it is seen in it, but never as well as itself");
}

// Of a cord only what is sewn with metal shines. That of a rug is wool, as the rug is.
void test_cord() {
    static const Grit grit;
    GroundPlace here;
    here.cloth = 1.05f, here.inner = -9;
    const auto gloss = [&](int kind) { return shade_cloth(here, grit, style_of(kind), 0).gloss; };
    const float sewn = gloss(Style::kCloths + 1), rug = gloss(Style::kRug), woven = gloss(Style::kCloths);
    check(sewn > 0.4f && rug < 0.15f && woven < 0.15f, "the cord of a carpet with metal in it shines, and no other: " + std::to_string(sewn) + ", " + std::to_string(rug) + ", " + std::to_string(woven));
}

// Below a window rain has come in. It lies at the foot of the wall and ends nowhere in a line.
void test_rain() {
    Room room = hall();
    GroundPlan plan = room.read(false, true, slates());
    constexpr float kX = 160, kHalf = 8;
    const GroundPlan::Drip drip = drip_below(plan, kX, -20, 0, 1, kHalf);
    check(drip.wide > drip.tall && std::fabs(drip.x - kX) < 0.1f && drip.y > kTile && drip.y < 4 * kTile, "it lies below its window, at the foot of the wall: " + std::to_string(drip.y));
    check(drip_below(plan, kX, -20, 0, -1, kHalf).wide == 0 && drip_below(plan, kX, 100, 0, 0, kHalf).wide == 0, "and nowhere if there is no floor");
    const GroundPlan::Drip beside = drip_below(plan, -12, 160, 1, 0, kHalf);
    check(beside.tall > beside.wide && beside.x > kTile && beside.x < 4 * kTile, "below one in the west it is as long as that");

    const Painted dry = paint(plan);
    plan.drips = {drip};
    const Painted wet = paint(plan);
    bool all_same = true;
    Mean gloss, dark;
    double steepest = 0;
    for (int y = kTile; y < 14 * kTile; y++) {
        double last = 1;
        for (int x = kTile; x < (kSide - 1) * kTile; x++) {
            const float across = static_cast<float>(x) + 0.5f, down = static_cast<float>(y) + 0.5f, far = std::hypot((across - drip.x) / drip.wide, (down - drip.y) / drip.tall);
            const double darker = bright_at(wet, x, y) / bright_at(dry, x, y);
            if (far > 2.1f) all_same = all_same && std::fabs(darker - 1) < 0.02 && std::abs(texel_at(wet, across, down)[0] - texel_at(dry, across, down)[0]) < 3;
            if (far < 0.3f) gloss.add(texel_at(wet, across, down)[0]), dark.add(darker);
            steepest = std::max(steepest, std::fabs(darker - last));
            last = darker;
        }
    }
    check(all_same, "it changes nothing further away");
    check(gloss.mean() > 235 && dark.mean() < 0.90 && dark.mean() > 0.75, "wet stone is darker and shines more: " + std::to_string(dark.mean()) + ", " + std::to_string(gloss.mean()));
    check(steepest < 0.09, "and it has no edge: " + std::to_string(steepest));

    GroundTexel cloth;
    cloth.paint({0.4f, 0.2f, 0.2f}, 1);
    cloth.gloss = 0.1f;
    lay_rain(1, true, cloth);
    check(cloth.red < 0.35f && cloth.gloss == 0.1f, "a carpet soaks it up");
}

}  // namespace

int main() {
    test_strip();
    test_fields();
    test_feet();
    test_cord();
    test_rain();
    return result();
}
