#include "view/ground_slabs.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "view/cells.h"
#include "view/chance.h"

namespace beyond {

namespace {

using Stone = GroundPlan::Stone;
constexpr int kPattern = 2 * kTile;
constexpr int kCell = 16;  // pixels across and down of each of SlabLayer's parts
constexpr int kPatch = 42;  // and of its patches

Slab::Side side_through(float x, float y, float across, float down) {
    const float far = std::hypot(across, down);
    return {across / far, down / far, -(across * x + down * y) / far};
}

struct Corner {
    float x, y;
};
Stone stone_of(uint8_t ground, std::initializer_list<Corner> corners) {
    Stone stone;
    stone.ground = ground;
    for (const Corner& corner : corners) {
        stone.corner_x[stone.corners] = corner.x;
        stone.corner_y[stone.corners++] = corner.y;
        stone.x += corner.x / static_cast<float>(corners.size());
        stone.y += corner.y / static_cast<float>(corners.size());
    }
    return stone;
}

// Those that fill the gaps between others
bool is_small(const Stone& stone) {
    float least = stone.x, most = stone.x;
    for (int i = 0; i < stone.corners; i++) least = std::min(least, stone.corner_x[i]), most = std::max(most, stone.corner_x[i]);
    return most - least < 9;
}

float brightness(const Paint& paint) { return 0.30f * paint.red + 0.59f * paint.green + 0.11f * paint.blue; }

// What the game gives it, red in the lowest byte: time has taken some of its fullness, and how bright it is its kind of ground says as well. Some have
// a paint of their own.
Paint weathered(uint32_t drawn, const GroundStyle::Tint& tint) {
    if (!drawn || tint.full <= 0) return tint.colour;
    const Paint game{static_cast<float>(drawn & 255) / 255, static_cast<float>(drawn >> 8 & 255) / 255, static_cast<float>(drawn >> 16 & 255) / 255};
    const float own = std::max(brightness(game), 0.01f), here = brightness(tint.colour), bright = here + (own - here) * tint.own;
    return mixed({bright, bright, bright}, {game.red * bright / own, game.green * bright / own, game.blue * bright / own}, tint.full);
}

// What is left of a stone. Every side takes at most one corner more than it brings.
struct Outline {
    static constexpr int kCorners = 32;
    int count = 0;
    Corner corners[kCorners];

    const Corner& operator[](int i) const { return corners[i]; }
    void add(const Corner& corner) {
        if (count < kCorners) corners[count++] = corner;
    }
    void cut(const Slab::Side& side) {
        float inside[kCorners];
        bool all = true;
        for (int i = 0; i < count; i++) all = (inside[i] = side.at(corners[i].x, corners[i].y)) >= 0 && all;
        if (all) return;
        const Outline whole = *this;
        count = 0;
        for (int i = 0; i < whole.count; i++) {
            const int after = (i + 1) % whole.count;
            const Corner &here = whole[i], &next = whole[after];
            const float from = inside[i], to = inside[after];
            if (from >= 0) add(here);
            if ((from >= 0) != (to >= 0)) add({here.x + (next.x - here.x) * from / (from - to), here.y + (next.y - here.y) * from / (from - to)});
        }
    }
};

// What lies inside of all these sides, without its sharpest corners: they are the first to break off. Of the others a few have gone, too: which ones,
// says roll().
template <typename Roll>
void shape(const Stone& stone, const std::vector<Slab::Side>& sides, const GroundStyle::Laying& laying, const Roll& roll, Slab& slab) {
    constexpr float kFar = 48;
    Outline outline{4, {{stone.x - kFar, stone.y - kFar}, {stone.x + kFar, stone.y - kFar}, {stone.x + kFar, stone.y + kFar}, {stone.x - kFar, stone.y + kFar}}};
    for (const Slab::Side& side : sides) outline.cut(side);
    const Outline whole = outline;
    for (int i = 0; i < whole.count; i++) {
        const Corner &before = whole[(i + whole.count - 1) % whole.count], &here = whole[i], &after = whole[(i + 1) % whole.count];
        const float first = std::max(std::hypot(before.x - here.x, before.y - here.y), 0.01f), second = std::max(std::hypot(after.x - here.x, after.y - here.y), 0.01f);
        const float across = (before.x - here.x) / first + (after.x - here.x) / second, down = (before.y - here.y) / first + (after.y - here.y) / second, far = std::hypot(across, down);
        constexpr float kSharp = 1.45f;  // the length of both ways together: 1.41 for a right angle, and more for a sharper one
        const float chip = far > 1.3f && roll(60 + i) < laying.chipped ? 0.9f + 1.5f * roll(76 + i) : 0.0f, off = std::max(far < kSharp ? 0.0f : 2.2f * (far - 1.2f) * laying.broken, chip);
        if (off <= 0) continue;
        outline.cut(side_through(here.x + across / far * off, here.y + down / far * off, across, down));
    }
    outline.count = std::min(outline.count, Slab::kMost);
    slab.left = slab.right = stone.x, slab.top = slab.bottom = stone.y;
    if (outline.count < 3) return;
    slab.left = slab.right = outline[0].x, slab.top = slab.bottom = outline[0].y;
    for (int i = 0; i < outline.count; i++) {
        const Corner &here = outline[i], &next = outline[(i + 1) % outline.count];
        slab.left = std::min(slab.left, here.x), slab.right = std::max(slab.right, here.x);
        slab.top = std::min(slab.top, here.y), slab.bottom = std::max(slab.bottom, here.y);
        if (std::hypot(next.x - here.x, next.y - here.y) > 0.01f) slab.sides[slab.count++] = side_through(here.x, here.y, here.y - next.y, next.x - here.x);
    }
    slab.x = (slab.left + slab.right) / 2, slab.y = (slab.top + slab.bottom) / 2;
    slab.wide = std::max((slab.right - slab.left) / 2, 0.5f), slab.tall = std::max((slab.bottom - slab.top) / 2, 0.5f);
}

}  // namespace

SlabLayer::SlabLayer(const GroundPlan& ground) : ground_(ground), columns_(ground.width() / kCell + 5),
      patches_(ground.width() / kPatch + 5, ground.height() / kPatch + 5, 47 + ground.whole * 64), waves_(32, 32, 49 + ground.whole * 64) {
    cells_.resize(static_cast<size_t>(columns_ * (ground.height() / kCell + 5)));
    for (const Stone& stone : ground.stones) {
        add(stone);
        uint32_t& lightest = lightest_[stone.ground];
        if (GroundPlan::bright_of(stone.colour) > GroundPlan::bright_of(lightest)) lightest = stone.colour;
    }
    for (int kind = 0; kind < GroundStyle::kKinds; kind++) {
        if (!ground.kinds[static_cast<size_t>(kind)].is_there) continue;
        const GroundStyle::Way way = style_of(kind).laying.way;
        if (way == GroundStyle::kCourses) lay_courses(static_cast<uint8_t>(kind));
        if (way == GroundStyle::kScaly) lay_scales(static_cast<uint8_t>(kind));
    }
    slabs_.reserve(stones_.size());
}

bool SlabLayer::step(int most) {
    if (slabs_.size() == stones_.size()) return false;
    for (int sum = 0; sum < most && slabs_.size() < stones_.size();) {
        const Stone& stone = stones_[slabs_.size()];
        // To ask all neighbours takes longer than to keep an outline.
        sum += style_of(stone.ground).laying.way == GroundStyle::kShared ? 4 : 1;
        slabs_.push_back(make(stone));
        slabs_.back().piece = static_cast<int>(slabs_.size());
        // Both arms of a scale
        const bool is_arm = style_of(stone.ground).laying.way == GroundStyle::kScaly && !is_small(stone);
        if (is_arm && stone.corner_x[0] < stone.x) slabs_.back().piece--;
    }
    return true;
}

std::vector<int>& SlabLayer::cell(float x, float y) {
    const int column = static_cast<int>(std::floor(x / kCell)) + 2, row = static_cast<int>(std::floor(y / kCell)) + 2;
    return cells_[static_cast<size_t>(std::clamp(row, 0, static_cast<int>(cells_.size()) / columns_ - 1) * columns_ + std::clamp(column, 0, columns_ - 1))];
}

// Lays it a little beside its place, unless it is one of those that are missing.
void SlabLayer::add(Stone stone) {
    const GroundStyle::Laying& laying = style_of(stone.ground).laying;
    const int x = column_of(stone.x, 1), y = row_of(stone.y, 1);
    const auto roll = [&](int which) { return static_cast<float>(chance(x, y, which + ground_.whole * 64)); };
    if (roll(40) < laying.fewer + laying.patchy * (2 * static_cast<float>(patches_.at(std::max(stone.x / kPatch + 1, 0.0f), std::max(stone.y / kPatch + 1, 0.0f))) - 1)) return;
    const float aside_x = (roll(41) - 0.5f) * 2 * laying.aside, aside_y = (roll(42) - 0.5f) * 2 * laying.aside;
    const float wide = 1 + laying.sizes * (roll(43) * 2 - 1), tall = wide * (1 + 0.5f * laying.sizes * (roll(44) * 2 - 1));
    for (int i = 0; i < stone.corners; i++) {
        stone.corner_x[i] = stone.x + (stone.corner_x[i] - stone.x) * wide + aside_x;
        stone.corner_y[i] = stone.y + (stone.corner_y[i] - stone.y) * tall + aside_y;
    }
    stone.x += aside_x;
    stone.y += aside_y;
    cell(stone.x, stone.y).push_back(static_cast<int>(stones_.size()));
    stones_.push_back(stone);
}

// Every third pixel and the last one are enough to know.
bool SlabLayer::shows(uint8_t kind, float left, float top, float right, float bottom) const {
    const int last_x = static_cast<int>(right) - 1, last_y = static_cast<int>(bottom) - 1;
    for (int y = static_cast<int>(std::floor(top)) + 1; y < last_y + 3; y += 3) {
        for (int x = static_cast<int>(std::floor(left)) + 1; x < last_x + 3; x += 3) {
            if (ground_.ground(std::min(x, last_x), std::min(y, last_y)) == kind) return true;
        }
    }
    return false;
}

// Row by row. Where each one lies does not depend on what lies around them, so all stay where they are when one of them breaks away.
void SlabLayer::lay_courses(uint8_t kind) {
    const GroundStyle::Laying& laying = style_of(kind).laying;
    const bool is_whole = laying.high > kTile;  // it goes with the drawing, which may have moved by a tile
    const float shift_x = is_whole && ground_.kinds[kind].phase & 1 ? kTile : 0, shift_y = is_whole && ground_.kinds[kind].phase & 2 ? kTile : 0;
    const float mean = (laying.least + laying.most) / 2, spread = (laying.most - laying.least) / 2, width = static_cast<float>(ground_.width());
    const auto put = [&](float left, float right, float top) {
        const float bottom = top + laying.high;
        if (right > left && shows(kind, left, top, right, bottom)) add(stone_of(kind, {{left, top}, {right, top}, {right, bottom}, {left, bottom}}));
    };
    for (int row = 0; static_cast<float>(row) * laying.high - shift_y < static_cast<float>(ground_.height()); row++) {
        const float top = static_cast<float>(row) * laying.high - shift_y;
        const auto roll = [&](int number, int which) { return static_cast<float>(chance(number, row, which + ground_.whole * 64)); };
        const float begin = mean > 2.5f * laying.high ? roll(0, 46) * mean : static_cast<float>(row & 1) * mean / 2;
        // Where one of them ends
        const auto end = [&](int number) { return static_cast<float>(number - 2) * mean + begin + (roll(number, 45) - 0.5f) * spread; };
        float left = is_whole ? shift_x - kPattern : end(0);
        for (int number = 1; left < width; number++) {
            const float right = is_whole ? left + (roll(number, 45) < 0.5f ? laying.least : laying.most) : end(number);
            put(left, right, top);
            left = right;
        }
    }
}

// Two arms that meet at the lower end of each, and a small square between them and the next ones
void SlabLayer::lay_scales(uint8_t kind) {
    constexpr float kHalf = kTile / 2;
    const float shift_x = ground_.kinds[kind].phase & 1 ? kTile : 0;
    for (float y = -kTile; y < static_cast<float>(ground_.height()); y += kTile) {
        for (float x = shift_x - kPattern; x < static_cast<float>(ground_.width() + kTile); x += kPattern) {
            if (shows(kind, x - kTile, y - kHalf, x + kTile, y + kTile)) {
                add(stone_of(kind, {{x + kHalf, y - kHalf}, {x + kTile, y}, {x, y + kTile}, {x - kHalf, y + kHalf}}));
                add(stone_of(kind, {{x - kHalf, y - kHalf}, {x - kTile, y}, {x, y + kTile}, {x + kHalf, y + kHalf}}));
            }
            const float middle = x + kTile;
            if (shows(kind, x + kHalf, y - kTile, middle + kHalf, y)) add(stone_of(kind, {{middle, y - kTile}, {middle + kHalf, y - kHalf}, {middle, y}, {middle - kHalf, y - kHalf}}));
        }
    }
}

// The mean colour that the game draws there, red in the lowest byte. Stones in rows of their own have only what lies below them.
uint32_t SlabLayer::drawn_at(const Stone& stone) const {
    if (stone.colour) return stone.colour;
    constexpr int kPoints = 6;
    float left = stone.x, top = stone.y, right = stone.x, bottom = stone.y;
    for (int i = 0; i < stone.corners; i++) {
        left = std::min(left, stone.corner_x[i]), right = std::max(right, stone.corner_x[i]);
        top = std::min(top, stone.corner_y[i]), bottom = std::max(bottom, stone.corner_y[i]);
    }
    uint32_t sum[3] = {}, count = 0;
    for (int i = 0; i < kPoints * kPoints; i++) {
        const auto between = [&](float from, float to, int part) { return static_cast<int>(std::floor(from + (to - from) * (static_cast<float>(part) + 0.5f) / kPoints)); };
        const int x = between(left, right, i % kPoints), y = between(top, bottom, i / kPoints);
        if (ground_.ground(x, y) != stone.ground) continue;
        const uint32_t drawn = ground_.drawn[static_cast<size_t>(y * ground_.width() + x)];
        for (int part = 0; part < 3; part++) sum[part] += drawn >> (8 * part) & 255;
        count++;
    }
    return count == 0 ? 0 : sum[0] / count | sum[1] / count << 8 | sum[2] / count << 16;
}

// How much of what lies around a stone is nothing, from 0 to 1.
float SlabLayer::open_at(float x, float y) const {
    constexpr float kReach = 13;
    int count = 0;
    for (int i = 0; i < 9; i++) count += ground_.ground(static_cast<int>(std::floor(x + kReach * static_cast<float>(i % 3 - 1))), static_cast<int>(std::floor(y + kReach * static_cast<float>(i / 3 - 1)))) == GroundStyle::kNothing;
    return std::min(static_cast<float>(count) / 3, 1.0f);
}

// A floor is laid over many years, cartload by cartload: which one the stones at a place of the whole floor came with. No line between two of them is straight.
int SlabLayer::delivery_at(float x, float y, float wide) const {
    const int column = static_cast<int>(std::floor(x / wide)), row = static_cast<int>(std::floor(y / wide));
    float least = 1e9f;
    int found = 0;
    for (int i = 0; i < 25; i++) {
        const int there_x = column + i % 5 - 2, there_y = row + i / 5 - 2;
        const auto roll = [&](int which) { return static_cast<float>(chance(there_x, there_y, which + ground_.whole * 64)); };
        const float across = x - (static_cast<float>(there_x) + roll(30)) * wide, down = y - (static_cast<float>(there_y) + roll(31)) * wide, far = across * across + down * down * (0.7f + 0.9f * roll(32));
        if (far < least) least = far, found = (there_y + 64) * 256 + there_x + 64;
    }
    return found;
}

// From -1 to 1. Long and soft: no stone lies on more than a part of one.
float SlabLayer::wave_at(float x, float y) const {
    constexpr double kLong = 23, kFar = 32 * 64;  // half of one in pixels, and no place may be below 0
    const double across = (ground_.left + static_cast<double>(x)) / kLong, down = (ground_.top + static_cast<double>(y)) / kLong;
    return static_cast<float>(waves_.at(0.88 * across - 0.47 * down + kFar, 0.47 * across + 0.88 * down + kFar) * 2 - 1);
}

Slab SlabLayer::make(Stone stone) {
    Slab slab;
    slab.ground = stone.ground;
    if (stone.covered) return slab;
    const GroundStyle& style = style_of(stone.ground);
    const GroundStyle::Laying& laying = style.laying;
    const bool is_arm = laying.way == GroundStyle::kScaly && !is_small(stone);
    // Where both arms of a scale meet
    const float middle = is_arm ? (stone.corner_x[0] + stone.corner_x[3]) / 2 : stone.x;
    const int seed_x = column_of(middle, 3), seed_y = row_of(stone.y, 3);
    const auto roll = [&](int which) { return static_cast<float>(chance(seed_x, seed_y, which + ground_.whole * 64)); };
    const auto around = [&](int which) { return roll(which) * 2 - 1; };
    // It has slipped, turned a little and sunk in.
    const float loose = laying.loose > 0 ? laying.loose * open_at(middle, stone.y) * roll(20) : 0;
    if (loose > 0) {
        const float turn = 0.20f * around(21), right = 1.3f * around(22), below = 1.5f * roll(23);
        const auto slip = [&](float& x, float& y) {
            const float across = x - middle, down = y - stone.y;
            x += loose * (right - turn * down), y += loose * (below + turn * across);
        };
        for (int i = 0; i < stone.corners; i++) slip(stone.corner_x[i], stone.corner_y[i]);
    }
    const float gap = laying.gap * (1 + laying.uneven * around(2)) + 0.85f * stone.buried;
    laying.way == GroundStyle::kShared ? share(stone, laying, gap) : keep(stone, gap);
    shape(stone, sides_, laying, [&](int which) { return static_cast<float>(chance(column_of(stone.x, 5), row_of(stone.y, 5), which)); }, slab);
    if (is_arm) slab.x = middle;
    slab.broad = std::min(std::min(slab.wide, slab.tall) / 5, 1.0f);
    slab.falls_across = 1 / (slab.wide * slab.wide), slab.falls_down = 1 / (slab.tall * slab.tall);
    slab.per_wide = 1 / std::max(slab.wide, 1.0f), slab.per_tall = 1 / std::max(slab.tall, 1.0f);
    slab.round = std::min(laying.round * (1 + 0.4f * around(1)), std::min(slab.wide, slab.tall) * 0.84f);
    slab.lift = laying.lift * around(3) - 0.40f * loose;
    slab.tilt_across = laying.tilt * around(4) + 0.05f * loose * around(24);
    slab.tilt_down = laying.tilt * around(5) + laying.slant + 0.04f * loose * around(25);
    if (stone.buried > 0) {
        slab.sunk = stone.buried;
        slab.lift -= 0.46f * slab.sunk;
        slab.tilt_across += 0.085f * slab.sunk * around(26);
        slab.tilt_down += 0.085f * slab.sunk * around(27);
    }
    if (laying.waves > 0) {
        // It lies on the earth below it, as that slopes there.
        constexpr float kReach = 4;
        slab.lift += laying.waves * wave_at(middle, stone.y);
        slab.tilt_across += laying.waves * (wave_at(middle + kReach, stone.y) - wave_at(middle - kReach, stone.y)) / (2 * kReach);
        slab.tilt_down += laying.waves * (wave_at(middle, stone.y + kReach) - wave_at(middle, stone.y - kReach)) / (2 * kReach);
    }
    if (roll(45) < laying.sunk && slab.broad > 0.6f) {
        slab.sunk = 0.5f + 0.5f * roll(46), slab.lift -= slab.sunk;
    } else if (roll(50) < laying.astray && slab.broad > 0.6f) {
        constexpr float kHigh = 0.38f, kLow = 0.30f, kLeans = 0.10f;
        const float which = roll(51), much = 0.6f + 0.4f * roll(52), way = 6.2832f * roll(53);
        if (which < 0.45f) slab.lift += kHigh * much;
        else if (which < 0.60f) slab.lift -= kLow * much;
        else slab.tilt_across += kLeans * much * std::cos(way), slab.tilt_down += kLeans * much * std::sin(way);
    }
    const GroundStyle::Tint& tint = style.tint;
    const Paint own = weathered(drawn_at(stone), tint);
    float tone = 1 + tint.tones * around(6), hue = tint.hues * around(7);
    if (tint.fields > 0) {
        // One that has been replaced since is of none of them.
        const bool is_swapped = roll(33) < tint.swapped;
        const int from = is_swapped ? seed_x * 64 + seed_y : delivery_at(static_cast<float>(ground_.left) + middle, static_cast<float>(ground_.top) + stone.y, tint.field);
        const auto other = [&](int which) { return static_cast<float>(chance(from, ground_.whole, which)) * 2 - 1; };
        tone *= 1 + tint.fields * other(34), hue += (is_swapped ? 0.12f : 0.35f) * tint.fields * other(35);
    }
    const auto aged = [&](const Paint& paint) { return Paint{paint.red * tone * (1 + hue), paint.green * tone, paint.blue * tone * (1 - hue)}; };
    slab.colour = aged(own);
    if (tint.apart > 0) slab.colour = kin(slab.colour, tint.kin[roll(47) < 0.5f ? 0 : 1], tint.apart * roll(48));
    if (style.shape.ring > 0) slab.strip = aged(weathered(lightest_[stone.ground], tint));
    slab.worn = laying.seamless ? 0.9f : 0.35f + 0.65f * roll(15);
    if (!laying.seamless) slab.grit_x = static_cast<int>(roll(8) * 256), slab.grit_y = static_cast<int>(roll(9) * 256);
    if (style.shape.fold > 0) {
        const float way = roll(16) * 6.2832f;
        slab.ridge = side_through(slab.x + 1.2f * around(17), slab.y + 1.2f * around(18), std::cos(way), std::sin(way));
    }
    slab.is_dark = is_dark(stone);
    if (style.sort == GroundStyle::kWood) slab.board = saw_board(slab.wide, slab.tall, [&](int which) { return roll(70 + which); });
    const bool is_halved = slab.broad >= 1 && roll(30) < style.shape.halved;
    if (is_halved || (slab.broad >= 1 && roll(36) < style.shape.cracked)) {
        const float way = roll(37) * 6.2832f;
        slab.is_cracked = true, slab.halves = is_halved ? 0.22f + 0.22f * roll(31) : 0;
        slab.ridge = side_through(slab.x + 0.3f * slab.wide * around(38), slab.y + 0.3f * slab.tall * around(39), std::cos(way), std::sin(way));
    }
    return slab;
}

bool SlabLayer::is_dark(const Stone& stone) const {
    const GroundPlan::Kind& kind = ground_.kinds[stone.ground];
    return 2 * GroundPlan::bright_of(stone.colour) < kind.darkest + kind.brightest;
}

// Halfway to every neighbour, and no further than its reach.
void SlabLayer::share(const Stone& stone, const GroundStyle::Laying& laying, float gap) {
    sides_.clear();
    const float smaller = laying.inlaid <= 0 ? 0 : is_dark(stone) ? -laying.inlaid : laying.inlaid;
    for (int i = 0; i < 25; i++) {
        const float x = stone.x + static_cast<float>((i % 5 - 2) * kCell), y = stone.y + static_cast<float>((i / 5 - 2) * kCell);
        for (const int other : cell(x, y)) {
            const Stone& there = stones_[static_cast<size_t>(other)];
            const float across = stone.x - there.x, down = stone.y - there.y, far = std::hypot(across, down);
            if (far < 0.01f || far > 2 * laying.far || style_of(there.ground).laying.whole) continue;
            sides_.push_back(side_through((stone.x + there.x) / 2, (stone.y + there.y) / 2, across, down));
            sides_.back().from -= gap;
            if (smaller != 0 && is_dark(there) != is_dark(stone)) sides_.back().from -= smaller;
        }
    }
    constexpr int kAround = 7;
    for (int i = 0; i < kAround; i++) {
        const float way = (static_cast<float>(i) + 0.35f) * 6.2832f / kAround;
        const float far = laying.far * (1 - 0.46f * stone.buried) * (0.72f + 0.28f * static_cast<float>(chance(column_of(stone.x, 7), row_of(stone.y, 7), 50 + i)));
        sides_.push_back(side_through(stone.x + std::cos(way) * far, stone.y + std::sin(way) * far, -std::cos(way), -std::sin(way)));
    }
}

void SlabLayer::keep(const Stone& stone, float gap) {
    sides_.clear();
    for (int i = 0; i < stone.corners; i++) {
        const int next = (i + 1) % stone.corners;
        Slab::Side side = side_through(stone.corner_x[i], stone.corner_y[i], stone.corner_y[i] - stone.corner_y[next], stone.corner_x[next] - stone.corner_x[i]);
        if (side.at(stone.x, stone.y) < 0) side = {-side.across, -side.down, -side.from};
        side.from -= gap;
        sides_.push_back(side);
    }
}

std::vector<Slab> lay_slabs(const GroundPlan& ground) {
    SlabLayer layer(ground);
    while (layer.step(1000)) {}
    return layer.take();
}

}  // namespace beyond
