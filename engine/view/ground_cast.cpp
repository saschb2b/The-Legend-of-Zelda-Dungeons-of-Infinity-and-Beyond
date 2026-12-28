#include "view/ground_cast.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/ground_styles.h"
#include "view/matter.h"
#include "view/relief.h"
#include "view/wall_faces.h"

namespace beyond {

namespace {

constexpr float kTurn = 6.2832f;
constexpr int kSeed = 2700;
constexpr float kInSnow = 0.955f;  // light from above on snow that lies on a stone

struct Ring { float in, high; };
// It has a side, and breaks to its top: what is round all over is a pebble and no stone that somebody has laid.
constexpr Ring kFine[] = {{-0.12f, 0}, {0.05f, 0.46f}, {0.34f, 0.84f}, {1.0f, 1.0f}}, kCoarse[] = {{-0.10f, 0}, {0.26f, 0.80f}, {1.0f, 1.0f}};
constexpr Ring kRoundFine[] = {{-0.12f, 0}, {0.05f, 0.30f}, {0.34f, 0.68f}, {1.0f, 0.96f}}, kRoundCoarse[] = {{-0.10f, 0}, {0.26f, 0.60f}, {1.0f, 0.96f}};

template <typename Type>
size_t bytes_in(const std::vector<Type>& all) { return all.capacity() * sizeof(Type); }

float soft(float from, float to, float value) {
    const float part = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// Between the four around a place, `from` is the first one of a row of `columns`
struct Between {
    int column, row;
    float right, below;
    Between(float x, float y, float size, int columns, int rows) {
        const float across = std::clamp(x / size, 0.0f, static_cast<float>(columns - 1) - 0.01f), down = std::clamp(y / size, 0.0f, static_cast<float>(rows - 1) - 0.01f);
        column = static_cast<int>(across), row = static_cast<int>(down);
        right = across - static_cast<float>(column), below = down - static_cast<float>(row);
    }
    float of(const std::vector<uint8_t>& from, int columns) const {
        const auto at = [&](int i) { return static_cast<float>(from[static_cast<size_t>((row + i / 2) * columns + column + i % 2)]); };
        return (at(0) * (1 - right) + at(1) * right) * (1 - below) + (at(2) * (1 - right) + at(3) * right) * below;
    }
};

}  // namespace

uint8_t GroundCast::number_of(float height) { return static_cast<uint8_t>(std::clamp((height + kDeepest) * kParts + 0.5f, 0.0f, 255.0f)); }

size_t GroundCast::bytes() const {
    return bytes_in(high) + bytes_in(looks) + bytes_in(open) + bytes_in(squares) + bytes_in(under) + bytes_in(stones) + bytes_in(rays) + bytes_in(crumbs) + bytes_in(parts);
}

int GroundCast::part_at(float at_x, float at_y) const {
    const auto part = [](float at, int count) { return std::clamp(static_cast<int>(at) / kPart, 0, count - 1); };
    return part(at_y, down()) * across() + part(at_x, across());
}

float GroundCast::high_at(float at_x, float at_y) const { return Between(at_x, at_y, static_cast<float>(cell), columns, rows).of(high, columns) / kParts - kDeepest; }

float GroundCast::open_at(float at_x, float at_y) const { return Between(at_x, at_y, kSquare, wide_columns, wide_rows).of(open, wide_columns) / 255; }

float GroundCast::under_at(float at_x, float at_y) const { return Between(at_x, at_y, kSquare, wide_columns, wide_rows).of(under, wide_columns) / kUnderParts; }

float GroundCast::roll(const Stone& stone, int which) const {
    const auto third = [](float at, int from) { return static_cast<int>(std::floor((at + static_cast<float>(from)) * 3)); };
    return static_cast<float>(chance(third(stone.x, left), third(stone.y, top), kSeed + 10 + which + whole * 64));
}

GroundCast::Making GroundCast::begin(int part) const {
    const Part& one = parts[static_cast<size_t>(part)];
    return {part, 0, one.stones, one.stones, one.crumbs, {}, {}};
}

bool GroundCast::step(Making& making) const {
    constexpr int kRows = 8;           // of squares,
    constexpr size_t kCorners = 2000;  // and so many corners of stones, about
    const int first = making.part % across() * kSquares, line = making.part / across() * kSquares;
    const Part& next = parts[static_cast<size_t>(making.part) + 1];
    const size_t until = making.corners.size() + kCorners;
    const auto end = [&](int first_one) {
        for (int layer = first_one; layer < kLayers; layer++) making.until[layer] = static_cast<uint32_t>(making.corners.size() / 4);
    };
    // Snow over a stone is the same snow as that beside it.
    if (snows && making.row == kSquares && making.pillow < next.stones) {
        while (making.pillow < next.stones && making.corners.size() < until) {
            if (const Stone& stone = stones[making.pillow++]; stone.is_buried) put_pillow(making, stone);
        }
        end(kEarth);
        return true;
    }
    // Once for earth, and where there is sand once more for that
    if (const int layer = making.row / kSquares; layer < (has_sand ? kStony : kSandy)) {
        for (int i = 0; i < kRows; i++, making.row++) {
            const int row = line + making.row % kSquares;
            for (int column = first; row < wide_rows - 1 && column < std::min(first + kSquares, wide_columns - 1); column++) put_square(making, column, row, layer == kSandy);
        }
        end(layer);
        return true;
    }
    if (making.stone == next.stones && making.crumb == next.crumbs) return false;
    while (making.stone < next.stones && making.corners.size() < until) {
        if (const Stone& stone = stones[making.stone++]; !stone.is_buried) put_stone(making, stone);
    }
    while (making.crumb < next.crumbs && making.corners.size() < until) put_crumb(making, crumbs[making.crumb++]);
    end(kStony);
    return true;
}

void GroundCast::add(Making& making, const Point& at, const Point& normal, float light, float lit, float u, float v) const {
    constexpr float kMatter = Relief::kMatter * static_cast<float>(static_cast<int>(Matter::kGround));
    const auto place = [](float part, float from) { return static_cast<double>(part + from); };
    float rises = 0, falls_x = normal.x, falls_y = normal.y;
    if (!under.empty()) {
        // It leans with what it lies on.
        const float up = std::sqrt(std::max(1 - normal.x * normal.x - normal.y * normal.y, 0.0f));
        falls_x += up * (under_at(at.x - kSquare, at.y) - under_at(at.x + kSquare, at.y)) / (2 * kSquare), falls_y += up * (under_at(at.x, at.y - kSquare) - under_at(at.x, at.y + kSquare)) / (2 * kSquare);
        const float length = std::max(std::sqrt(falls_x * falls_x + falls_y * falls_y + up * up), 0.01f);
        rises = under_at(at.x, at.y), falls_x /= length, falls_y /= length;
    }
    making.corners.push_back(WallFaces::corner(place(at.x, x), place(at.y, y), place(at.z + rises, floor), static_cast<double>(falls_x), static_cast<double>(falls_y), static_cast<double>(light), static_cast<double>(lit),
                                               place(std::clamp(u, 0.2f, static_cast<float>(width) - 0.2f), x), place(std::clamp(v, 0.2f, static_cast<float>(height) - 0.2f), y + kMatter)));
}

// --- The earth -------------------------------------------------------------------------------------------------------

void GroundCast::put_square(Making& making, int column, int row, bool sand) const {
    const uint8_t square = squares[static_cast<size_t>(row * (wide_columns - 1) + column)], what = square & kQuads;
    if (((square & kSand) != 0) != sand) return;
    if (what == kOne) put_quad(making, column * (kSquare / cell), row * (kSquare / cell), kSquare / cell);
    for (int i = 0; what == kFour && i < 4; i++) put_quad(making, 2 * column + i % 2, 2 * row + i / 2, 1);
}

// `column`, `row` and `wide` are knots.
void GroundCast::put_quad(Making& making, int column, int row, int wide) const {
    const float size = static_cast<float>(wide * cell);
    const bool is_small = is_full() && wide == 1;
    // For the light a large one is as high as it looks, and a small one as high as it is.
    const auto number = [&](int at_column, int at_row) {
        if (is_small) return height_of(high[static_cast<size_t>(std::clamp(at_row, 0, rows - 1) * columns + std::clamp(at_column, 0, columns - 1))]);
        return height_of(looks[static_cast<size_t>(std::clamp(at_row / wide, 0, wide_rows - 1) * wide_columns + std::clamp(at_column / wide, 0, wide_columns - 1))]);
    };
    for (const int i : {1, 0, 2, 3}) {
        const int right = column + i % 2 * wide, below = row + i / 2 * wide;
        const float at_x = static_cast<float>(right * cell), at_y = static_cast<float>(below * cell);
        // Beyond the last one it is as high as there.
        const float falls_x = (number(right - wide, below) - number(right + wide, below)) / (2 * size), falls_y = (number(right, below - wide) - number(right, below + wide)) / (2 * size);
        const float length = std::sqrt(1 + falls_x * falls_x + falls_y * falls_y);
        const float light = is_small ? open_at(at_x, at_y) : static_cast<float>(open[static_cast<size_t>(below / wide * wide_columns + right / wide)]) / 255;
        add(making, {at_x, at_y, height_of(high[static_cast<size_t>(below * columns + right)])}, {falls_x / length, falls_y / length, 1 / length}, light, 1, at_x, at_y);
    }
}

// --- The stones ------------------------------------------------------------------------------------------------------

void GroundCast::find_ways(const Stone& stone, Rings& rings) const {
    for (int i = 0; i < stone.count; i++) {
        const float way = (static_cast<float>(i) + 0.4f * (roll(stone, 40 + i) - 0.5f)) / static_cast<float>(stone.count) * kTurn, across = std::cos(way) * stone.wide, down = std::sin(way) * stone.tall;
        const float length = std::hypot(across, down);
        rings.way_x[i] = across / length, rings.way_y[i] = down / length;
    }
}

// Rings around it, from its foot in the earth over its worn rim to its middle. No part of the rim is like the next one, and here and there a piece has broken off.
void GroundCast::find_rings(const Stone& stone, const uint16_t* far, Rings& rings) const {
    constexpr int kKnots = 8, kChips = 4;
    constexpr float kIn[] = {0, 0.08f, 0.85f, 0.70f}, kLow[] = {0, 0.08f, 0.20f, 0.06f};  // Its outline stays: only the edge of its top is gone there.
    constexpr float kHides = 0.25f;  // so deep its foot lies in the earth
    constexpr float kRound = 0.72f;  // the part of a loose one that is rim
    const Ring* const rims = stone.is_loose ? is_full() ? kRoundFine : kRoundCoarse : is_full() ? kFine : kCoarse;
    find_ways(stone, rings);
    rings.count = is_full() ? 4 : 3;
    float worn[kKnots], uneven[kKnots], chips[kChips][3];
    for (int i = 0; i < kKnots; i++) worn[i] = roll(stone, i), uneven[i] = (roll(stone, 80 + i) - 0.5f) * 0.18f;
    for (int i = 0; i < kChips; i++) {
        chips[i][0] = roll(stone, 20 + i) * kTurn, chips[i][1] = (0.6f + 1.2f * roll(stone, 24 + i)) / std::max(stone.wide, 1.0f);
        chips[i][2] = roll(stone, 28 + i) < 0.6f ? 0.4f + 0.6f * roll(stone, 32 + i) : 0;
    }
    for (int i = 0; i < stone.count; i++) {
        const float turned = (static_cast<float>(i) + 0.4f * (roll(stone, 40 + i) - 0.5f)) / static_cast<float>(stone.count), knot = turned * kKnots, part = knot - std::floor(knot), between = part * part * (3 - 2 * part);
        const int before = static_cast<int>(knot + kKnots) % kKnots, after = (before + 1) % kKnots;
        const auto along = [&](const float (&all)[kKnots]) { return all[before] + (all[after] - all[before]) * between; };
        float broken = 0;
        for (int one = 0; one < kChips && !stone.is_loose; one++) broken = std::max(broken, chips[one][2] * soft(chips[one][1], 0.35f * chips[one][1], std::fabs(std::remainder(turned * kTurn - chips[one][0], kTurn))));
        rings.far[i] = static_cast<float>(far[i]) / kFar;
        const float wide = stone.is_loose ? kRound * rings.far[i] : std::min(0.70f + 0.95f * along(worn), 0.34f * rings.far[i]);
        for (int ring = 0; ring < rings.count; ring++) {
            const int like = is_full() ? ring : ring + (ring > 0);
            const float in = rims[ring].in * wide + kIn[like] * broken, reach = std::max(rings.far[i] - in, 0.2f), at_x = stone.x + rings.way_x[i] * reach, at_y = stone.y + rings.way_y[i] * reach;
            const float high_there = std::max(stone.top_at(at_x, at_y), kLeast) * (rims[ring].high - kLow[like] * broken) + (ring + 1 == rings.count ? along(uneven) : 0);
            Point& point = rings.points[ring][i] = {at_x, at_y, ring > 0 ? high_there : high.empty() ? 0 : std::clamp(high_at(at_x, at_y) - kHides, -0.6f, 0.0f)};
            if (ring > 0) rings.is_white[ring][i] = put_in_snow(point);
        }
    }
    rings.middle = {stone.x, stone.y, stone.high + (roll(stone, 90) - 0.5f) * 0.18f + std::clamp(style_of(stone.ground).shape.dome, -0.12f, 0.12f)};
    rings.is_middle_white = put_in_snow(rings.middle);
}

// Where snow lies on a stone that is one body with the snow around it, and only a hair higher.
bool GroundCast::put_in_snow(Point& point) const {
    constexpr float kOver = 0.03f;
    if (!snows || high.empty()) return false;
    const float snow = high_at(point.x, point.y);
    if (point.z >= snow + kThin) return false;
    point.z = std::max(point.z, snow + kOver);
    return true;
}

// Which way the net faces there, for the light as put_quad() has it
GroundCast::Point GroundCast::normal_at(float at_x, float at_y) const {
    const int column = std::clamp(static_cast<int>(at_x) / kSquare, 0, wide_columns - 2), row = std::clamp(static_cast<int>(at_y) / kSquare, 0, wide_rows - 2);
    const bool is_small = is_full() && (squares[static_cast<size_t>(row * (wide_columns - 1) + column)] & kQuads) == kFour;
    const float size = static_cast<float>(is_small ? cell : kSquare);
    const auto number = [&](float x_there, float y_there) { return is_small ? high_at(x_there, y_there) : Between(x_there, y_there, kSquare, wide_columns, wide_rows).of(looks, wide_columns) / kParts; };
    const float falls_x = (number(at_x - size, at_y) - number(at_x + size, at_y)) / (2 * size), falls_y = (number(at_x, at_y - size) - number(at_x, at_y + size)) / (2 * size);
    const float length = std::sqrt(1 + falls_x * falls_x + falls_y * falls_y);
    return {falls_x / length, falls_y / length, 1 / length};
}

// Snow over a stone is a little higher than beside it, the less the deeper that lies. Over one that stands out of the snow it is a cushion with a round rim.
void GroundCast::put_pillow(Making& making, const Stone& stone) const {
    constexpr float kHides = 0.04f, kHigh = 0.26f, kDeep = 0.9f, kTall = 0.15f;
    struct Ring { float off, high, leans; };  // so far from its edge, so much of its height, and so steep for that
    constexpr Ring kLow[] = {{0.5f, 0, 0}, {-2.0f, 1, 0.70f}, {-kPart, 1.15f, 0}}, kCushion[] = {{0.9f, 0, 0.12f}, {-0.6f, 0.62f, 0.42f}, {-2.6f, 0.96f, 0.16f}, {-kPart, 1.05f, 0}};
    Rings rings;
    find_ways(stone, rings);
    const float snow = high_at(stone.x, stone.y), over = std::max(stone.high - snow, 0.0f), rises = kHigh * std::exp(-std::max(snow - stone.high, 0.0f) / kDeep) + over;
    const Ring* const all = over > kTall ? kCushion : kLow;
    const int count = stone.count, last = static_cast<int>(over > kTall ? std::size(kCushion) : std::size(kLow)) - 1;
    const auto put = [&](int ring, int at) {
        const int i = at % count;
        const float edge = ring == last ? 0 : static_cast<float>(rays[stone.rays + static_cast<size_t>(i)]) / kFar, far = ring == last ? 0 : std::max(edge + all[ring].off, 0.4f * edge);
        const float across = rings.way_x[i], down = rings.way_y[i], lean = ring == last ? 0 : all[ring].leans * rises;
        const Point point{stone.x + across * far, stone.y + down * far, 0}, net = normal_at(point.x, point.y);  // Its rim takes the light as the snow does in which it ends.
        const float falls_x = net.x / net.z + across * lean, falls_y = net.y / net.z + down * lean, up = 1 / std::sqrt(1 + falls_x * falls_x + falls_y * falls_y);
        const float lies = high_at(point.x, point.y) + (ring == 0 ? -kHides : all[ring].high * rises);
        add(making, {point.x, point.y, lies}, {falls_x * up, falls_y * up, up}, kInSnow, 1, point.x, point.y);
    };
    const auto is_mine = [&](int i, float part) {
        const float far = part * static_cast<float>(rays[stone.rays + static_cast<size_t>(i % count)]) / kFar;
        return is_here(stone.x + rings.way_x[i % count] * far, stone.y + rings.way_y[i % count] * far);  // Two rooms know a stone on the line between them.
    };
    for (int ring = 0; ring + 1 < last; ring++) {
        for (int i = 0; i < count; i++) {
            if (is_mine(i, 0.8f)) put(ring, i + 1), put(ring, i), put(ring + 1, i), put(ring + 1, i + 1);
        }
    }
    for (int i = 0; i < count; i += 2) {
        if (is_mine(i + 1, 0.4f)) put(last - 1, i + 2), put(last - 1, i + 1), put(last - 1, i), put(last, 0);
    }
}

void GroundCast::put_stone(Making& making, const Stone& stone) const {
    Rings rings;
    find_rings(stone, rays.data() + stone.rays, rings);
    const int count = stone.count, last = rings.count;
    const auto& points = rings.points;
    // Little light gets down to its foot, and there it shows the painted joint: seen from the side that is the dark line around every stone. Its rim shows
    // what lies a little further in, for the light along its edge is painted, too.
    constexpr float kOpen[] = {0.40f, 0.62f, 0.90f, 1}, kLit[] = {0.36f, 0.80f, 1, 1}, kJoint = 0.25f, kPicture = 0.7f, kDusty = 0.78f, kMiddle = 0.35f;
    constexpr float kBare = 0.80f, kSnowy = 0.94f, kBright = 0.92f;  // light from above on bare earth beside a stone and on snow there, and what is left of it at the side of that
    const float dull = stone.is_loose ? kDusty : 1;  // It is of one colour, that of the floor below its middle.
    const auto put = [&](int ring, int i) {
        if (ring == last && rings.is_middle_white) return add(making, rings.middle, normal_at(stone.x, stone.y), kInSnow, 1, stone.x, stone.y);
        if (ring == last) return add(making, rings.middle, {-stone.across, -stone.down, 1}, 1, dull, stone.x, stone.y);
        const Point &here = points[ring][i], &before = points[ring][(i + count - 1) % count], &next = points[ring][(i + 1) % count];
        // White over its rim, it takes the light as the snow around it: its own side lies deep below that. So does its foot there.
        if (rings.is_white[std::max(ring, 1)][i]) return add(making, here, normal_at(here.x, here.y), kInSnow, 1, here.x, here.y);
        const Point &out = points[std::max(ring - 1, 0)][i], &in = ring + 1 < last ? points[ring + 1][i] : rings.middle;
        const Point along{next.x - before.x, next.y - before.y, next.z - before.z}, across{in.x - out.x, in.y - out.y, in.z - out.z};
        Point normal{along.y * across.z - along.z * across.y, along.z * across.x - along.x * across.z, along.x * across.y - along.y * across.x};
        const float length = std::copysign(std::max(std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z), 0.0001f), normal.z);
        normal = {normal.x / length, normal.y / length, normal.z / length};
        const float far = std::hypot(here.x - stone.x, here.y - stone.y);
        const float shown = stone.is_loose ? kMiddle * far : ring == 0 ? rings.far[i] + kJoint : std::min(far, std::max(rings.far[i] - kPicture, 0.45f * rings.far[i]));
        const int like = is_full() || ring == 0 ? ring : ring + 1;
        float light = kOpen[like], lit = kLit[like] * dull;
        // Snow that lies around it fills the joint and leans against its side. That ends in it, and in no dark line.
        if (const float white = snows && like < 2 ? soft(kBare, kSnowy, open_at(here.x, here.y)) : 0; white > 0) {
            const Point net = normal_at(here.x, here.y);
            const float leans = white * (like == 0 ? 0.75f : 0.35f);
            normal = {normal.x + (net.x - normal.x) * leans, normal.y + (net.y - normal.y) * leans, normal.z + (net.z - normal.z) * leans};
            const float size = std::max(std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z), 0.01f);
            normal = {normal.x / size, normal.y / size, normal.z / size};
            light += (kBright - light) * white, lit += (kBright * dull - lit) * white;
        }
        add(making, here, normal, light, lit, stone.x + rings.way_x[i] * shown, stone.y + rings.way_y[i] * shown);
    };
    const auto put_all = [&](const int (&at)[4][2]) {
        // Two rooms know a stone on the line between them. Each has what lies on its own side.
        float right = 0, below = 0;
        for (const auto& [ring, i] : at) {
            const Point& one = ring == last ? rings.middle : points[ring][i % count];
            right += one.x / 4, below += one.y / 4;
        }
        if (!is_here(right, below)) return;
        // What is all white lies below the snow around it, and only its dark foot would look out.
        const auto is_white = [&](int ring, int i) { return ring < last && rings.is_white[std::max(ring, 1)][i % count]; };
        if (std::all_of(std::begin(at), std::end(at), [&](const int (&one)[2]) { return is_white(one[0], one[1]); })) return;
        for (const auto& [ring, i] : at) put(ring, i % count);
    };
    for (int ring = 0; ring + 1 < last; ring++) {
        for (int i = 0; i < count; i++) put_all({{ring, i + 1}, {ring, i}, {ring + 1, i}, {ring + 1, i + 1}});
    }
    for (int i = 0; i < count; i += 2) put_all({{last - 1, i + 2}, {last - 1, i + 1}, {last - 1, i}, {last, 0}});
}

void GroundCast::put_crumb(Making& making, const Crumb& crumb) const {
    constexpr int kRays = 8;
    constexpr float kDull = 0.75f;  // Earth sticks to it.
    const auto one = [&](int which) { return static_cast<float>(chance(crumb.column + left / Crumb::kStep, crumb.row + top / Crumb::kStep, kSeed + 100 + which + whole * 64)); };
    const float at_x = (static_cast<float>(crumb.column) + one(0)) * Crumb::kStep, at_y = (static_cast<float>(crumb.row) + one(1)) * Crumb::kStep, wide = static_cast<float>(crumb.wide) / Crumb::kWide;
    const float tall = wide * (0.55f + 0.35f * one(5)), foot = high_at(at_x, at_y) - 0.25f * tall, u = static_cast<float>(crumb.u) / Crumb::kPlace, v = static_cast<float>(crumb.v) / Crumb::kPlace;
    const float turn = one(9) * kTurn, thin = 0.62f + 0.38f * one(10), cosine = std::cos(turn), sine = std::sin(turn);
    Point rim[2][kRays], normals[2][kRays];
    for (int i = 0; i < kRays; i++) {
        const float way = static_cast<float>(i) * kTurn / kRays, own = 1 + 0.35f * (one(20 + i) - 0.5f), along = std::cos(way) * wide * own, beside = std::sin(way) * wide * thin * own;
        const float off_x = along * cosine - beside * sine, off_y = along * sine + beside * cosine, length = std::max(std::hypot(off_x, off_y), 0.01f);
        for (int ring = 0; ring < 2; ring++) {
            const float part = ring ? 0.66f : 1.0f, falls = ring ? 0.60f : 0.93f;
            rim[ring][i] = {at_x + off_x * part, at_y + off_y * part, foot + (ring ? tall * (0.72f + 0.2f * one(30 + i)) : 0)};
            normals[ring][i] = {off_x / length * falls, off_y / length * falls, 0};
        }
    }
    const auto put = [&](int ring, int i) {
        i %= kRays;
        if (ring == 2) return add(making, {at_x, at_y, foot + tall}, {0, 0, 1}, 1, kDull, u, v);
        const Point& place = rim[ring][i];
        add(making, place, normals[ring][i], ring ? 0.95f : 0.45f, ring ? kDull : 0.4f, u + (place.x - at_x) * 0.6f, v + (place.y - at_y) * 0.6f);
    };
    for (int i = 0; i < kRays; i++) put(0, i + 1), put(0, i), put(1, i), put(1, i + 1);
    for (int i = 0; i < kRays; i += 2) put(1, i + 2), put(1, i + 1), put(1, i), put(2, 0);
}

}  // namespace beyond
