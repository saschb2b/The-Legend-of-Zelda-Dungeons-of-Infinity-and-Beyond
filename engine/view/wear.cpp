#include "view/wear.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>

#include "draw/tiles.h"
#include "view/chance.h"

namespace beyond {

namespace {

// --- What each kind of dungeon looks like ----------------------------------------------------------------------------

// Lies along the walls, and most of all where two of them meet.
struct Drift {
    uint32_t light = 0, body = 0, shade = 0;
    float reach = 0;    // pixels from a wall. 0 for none
    float rough = 0;    // how ragged its edge is
    float most = 0;     // how much of the floor it hides
    float joints = 0;   // so much further it goes in the joints of stones
};
// Something small beside a wall: 1 to 3 are its colours from dark to light, a comma is its shadow.
struct Motif {
    int width, height;
    const char* picture;
};
struct Things {
    uint32_t colours[3] = {};
    float often = 0;    // on so many of the tiles along the walls
    const Motif* motifs = nullptr;
    int count = 0;
};
struct Style {
    float tones = 0;    // how much brighter or darker a stone is
    float bevel = 0;    // how much brighter and darker its edges are
    float worn = 0;     // so many have lost their corners,
    float uneven = 0;   // so many lie a little higher or deeper than the others,
    float cracked = 0;  // and so many tiles have a crack
    Drift drift;
    Things things;
};

constexpr Motif kPebbles[] = {{3, 3, "33.322.1,"}, {4, 3, ".33.3221.11,"}, {5, 2, "32.3,1,.1,"}};
constexpr Motif kStraw[] = {{9, 4, "......33....3322..3322....,.,,,....."}, {7, 5, "3.......33.......23.......23.....,,"}, {6, 3, "3322.....223....,,"}};
constexpr Motif kBones[] = {{8, 3, ".3....3.33222233.3,,,,3,"}, {5, 6, "33....23....23...23..23,.33,.."}, {4, 2, "33223,,3"}};
constexpr Motif kBubbles[] = {{3, 3, ".3.3.1.1."}, {5, 3, "3...3...2.1..3."}, {2, 2, "3112"}};
constexpr Motif kLeaves[] = {{4, 3, "..33.32211.,"}, {3, 3, "3..22..21"}, {5, 3, "33...2233..,,1."}};
constexpr Motif kSeashells[] = {{5, 4, ".323.3232332323.121,"}, {5, 4, ".33..3223.32123.111,"}, {5, 5, "..3..33233.323..3.3,2...2"}, {3, 2, "322.1,"}};
constexpr Motif kShards[] = {{4, 6, "..3..32..32132212211.,,,"}, {3, 4, ".3.321321.,,"}, {5, 3, "..3..3321.211,,"}};

template <size_t kCount>
constexpr bool are_whole(const Motif (&motifs)[kCount]) {
    for (const Motif& motif : motifs) {
        if (std::string_view(motif.picture).size() != static_cast<size_t>(motif.width) * static_cast<size_t>(motif.height)) return false;
    }
    return true;
}
static_assert(are_whole(kPebbles) && are_whole(kStraw) && are_whole(kBones) && are_whole(kBubbles) && are_whole(kLeaves) &&
              are_whole(kSeashells) && are_whole(kShards), "a mark for every pixel");

template <size_t kCount>
constexpr Things things(uint32_t dark, uint32_t body, uint32_t light, float often, const Motif (&motifs)[kCount]) {
    return {{dark, body, light}, often, motifs, static_cast<int>(kCount)};
}

constexpr int kKinds = 12, kRuins = 7, kLair = 10, kFortress = 11;
constexpr Style kStyles[kKinds] = {
    {0.075f, 0.09f, 0.16f, 0.05f, 0.020f, {}, {}},  // the castle
    {0.120f, 0.08f, 0.40f, 0.12f, 0.030f, {0x5f8a58, 0x3c6244, 0x243c30, 11, 0.9f, 0.60f, 0.24f}, things(0x3c3a40, 0x5c5a62, 0x86848c, 0.05f, kPebbles)},
    {0.090f, 0.05f, 0.30f, 0.08f, 0.030f, {0x7a6a48, 0x5a4a32, 0x382c20, 12, 0.8f, 0.45f, 0.18f}, things(0x7a6030, 0xa88a48, 0xd0b870, 0.10f, kStraw)},
    {0.100f, 0.06f, 0.30f, 0.12f, 0.040f, {0xb0ac98, 0x8c8874, 0x4c4a40, 14, 0.8f, 0.50f, 0.10f}, things(0x6c6454, 0xb0a88c, 0xe0d8bc, 0.07f, kBones)},
    {0.080f, 0.05f, 0.30f, 0.08f, 0.020f, {0x78b060, 0x3f7a4c, 0x1e4434, 12, 0.9f, 0.70f, 0.22f}, things(0x2c6040, 0x58a060, 0xb0e090, 0.09f, kBubbles)},
    {},
    {0.075f, 0.05f, 0.30f, 0.10f, 0.030f, {0xd0b070, 0xb0904c, 0x6c5428, 26, 0.8f, 0.92f, 0.10f}, things(0x6c5434, 0x9c8054, 0xccb480, 0.04f, kPebbles)},
    {0.100f, 0.07f, 0.45f, 0.16f, 0.045f, {0x7fa870, 0x4c7a50, 0x28483a, 14, 1.0f, 0.75f, 0.30f}, things(0x3a5c34, 0x6a8f48, 0xa8c070, 0.08f, kLeaves)},
    {0.060f, 0.10f, 0.12f, 0.04f, 0.015f, {0xd8d0a8, 0xb0a888, 0x5c6488, 12, 0.9f, 0.70f, 0.10f}, things(0x9c6470, 0xd89c98, 0xf8e0d0, 0.06f, kSeashells)},
    {},
    {0.110f, 0.08f, 0.40f, 0.16f, 0.040f, {0x4c4448, 0x342c30, 0x181418, 12, 1.0f, 0.60f, 0.16f}, things(0x38303c, 0x645c68, 0x9c94a4, 0.08f, kShards)},
    {0.050f, 0.10f, 0.03f, 0.02f, 0.008f, {}, {}},  // the fortress
};

uint32_t scaled(uint32_t colour, double by) {
    uint32_t result = 0;
    for (int i = 0; i < 3; i++) result = result << 8 | static_cast<uint32_t>(std::min((colour >> (16 - 8 * i) & 0xff) * by, 255.0));
    return result;
}

}  // namespace

// --- What lies where -------------------------------------------------------------------------------------------------

WearPainter::WearPainter(const RoomTiles& tiles, const RoomCells& cells, bool upper, int number)
    : columns_(tiles.columns), rows_(tiles.rows), number_(number), light_(upper ? 1 : 0.62), grounds_(static_cast<size_t>(columns_ * rows_)),
      paint_(columns_ * kTile, rows_ * kTile) {
    read(tiles, upper);
    if (!kinds_) return;
    find_walls(cells, upper);
    const auto fill = [&](std::vector<float>& numbers, int step, int which) {
        const int across = columns_ * kTile / step + 2, down = rows_ * kTile / step + 2;
        numbers.reserve(static_cast<size_t>(across * down));
        for (int y = 0; y < down; y++) {
            for (int x = 0; x < across; x++) numbers.push_back(static_cast<float>(chance(x, y, which + number_)));
        }
    };
    fill(coarse_, kCoarse, 1000);
    fill(fine_, kFine, 2000);
}

void WearPainter::read(const RoomTiles& tiles, bool upper) {
    using Map = RoomTiles::Map;
    const Map floor = upper ? Map::kFloor : Map::kFloorLower;
    constexpr Map kOverUpper[] = {Map::kStairs, Map::kStairsDecor, Map::kWalls, Map::kDecor}, kOverLower[] = {Map::kWallsLower, Map::kDecorLower};
    for (int row = 0; row < rows_; row++) {
        for (int column = 0; column < columns_; column++) {
            const uint32_t tile = tiles.at(floor, column, row);
            const int number = static_cast<int>(tile & kTileNumber), across = number % Sheet::kColumns, down = number / Sheet::kColumns;
            FloorPattern pattern;
            if (!tile || tile != static_cast<uint32_t>(number) || !find_floor(across, down, pattern)) continue;
            Ground& ground = grounds_[static_cast<size_t>(row * columns_ + column)];
            ground.colour = pattern.colour;
            ground.kind = static_cast<int8_t>(pattern.kind);
            ground.is_kerb = pattern.is_kerb;
            ground.pattern = static_cast<uint8_t>((across & 1) | (pattern.is_lower_half ? 2 : 0));
            const auto is_empty = [&](Map map) { return tiles.at(map, column, row) == 0; };
            ground.is_free = upper ? std::all_of(std::begin(kOverUpper), std::end(kOverUpper), is_empty)
                                   : std::all_of(std::begin(kOverLower), std::end(kOverLower), is_empty);
            if (!ground.is_free) continue;
            kinds_ |= 1 << pattern.kind;
            if (!pattern.paving) continue;
            auto known = std::find_if(stones_.begin(), stones_.end(), [&](const auto& other) { return other.first == pattern.paving; });
            if (known == stones_.end()) known = stones_.insert(known, {pattern.paving, std::make_unique<const Stones>(*pattern.paving)});
            ground.stones = known->second.get();
        }
    }
}

// Doors are no walls here: nothing gathers where one walks.
void WearPainter::find_walls(const RoomCells& cells, bool upper) {
    const CellGrid& grid = cells.grid;
    std::vector<uint8_t> walls(grid.cells.size());
    const unsigned bits = upper ? kCellWall : kCellWall | kCellUnder | kCellCover;
    for (size_t i = 0; i < walls.size(); i++) walls[i] = (grid.cells[i] & bits) != 0;
    for (const Doorway& door : cells.doorways) {
        for (int at = 0; at < door.columns() * door.rows(); at++) {
            walls[grid.at(door.column + at % door.columns() + kRim, door.row + at / door.columns() + kRim)] = 0;
        }
    }
    const auto look = [&](int column, int row, int right, int down) {
        uint8_t far = 1;
        while (far < kFar && !walls[grid.at(column + right * far + kRim, row + down * far + kRim)]) far++;
        return far;
    };
    for (int row = 0; row < rows_; row++) {
        for (int column = 0; column < columns_; column++) {
            Ground& ground = grounds_[static_cast<size_t>(row * columns_ + column)];
            if (ground.kind < 0) continue;
            ground.west = look(column, row, -1, 0);
            ground.north = look(column, row, 0, -1);
            ground.east = look(column, row, 1, 0);
            ground.south = look(column, row, 0, 1);
        }
    }
}

const WearPainter::Ground* WearPainter::ground_at(int x, int y) const {
    if (x < 0 || y < 0 || x >= columns_ * kTile || y >= rows_ * kTile) return nullptr;
    const Ground& found = ground(x / kTile, y / kTile);
    return found.kind >= 0 && found.is_free ? &found : nullptr;
}

double WearPainter::roll(int x, int y, int which) const { return chance(x, y, which + number_ * 64); }

double WearPainter::soft(int x, int y) const {
    const auto between = [&](const std::vector<float>& numbers, int step) {
        const int across = columns_ * kTile / step + 2, column = x / step, row = y / step;
        const float right = static_cast<float>(x - column * step) / static_cast<float>(step), down = static_cast<float>(y - row * step) / static_cast<float>(step);
        const float* const at = &numbers[static_cast<size_t>(row * across + column)];
        return (at[0] * (1 - right) + at[1] * right) * (1 - down) + (at[across] * (1 - right) + at[across + 1] * right) * down;
    };
    return 0.6 * between(coarse_, kCoarse) + 0.4 * between(fine_, kFine);
}

// 1 at a wall and up to 2 where two of them meet, and less for every pixel away from them. 0 as far as `reach`.
double WearPainter::closeness(const Ground& ground, int x, int y, double reach) const {
    const auto part = [&](int tiles, int pixels) { return tiles == kFar ? 0.0 : std::max(1 - ((tiles - 1) * kTile + pixels) / reach, 0.0); };
    const int across = x % kTile, down = y % kTile;
    return std::max(part(ground.west, across), part(ground.east, kTile - 1 - across)) + std::max(part(ground.north, down), part(ground.south, kTile - 1 - down));
}

// --- Painting --------------------------------------------------------------------------------------------------------

bool WearPainter::step() {
    constexpr int kRowsAtOnce = 8;
    if (!kinds_ || next_ >= 2 * rows_) return false;
    for (int i = 0; i < kRowsAtOnce && next_ < 2 * rows_; i++, next_++) {
        const int row = next_ % rows_;
        for (int column = 0; column < columns_; column++) {
            const Ground& here = ground(column, row);
            if (here.kind < 0 || !here.is_free) continue;
            if (next_ < rows_) paint_floor(column, row, here);
            else paint_things(column, row, here);
        }
    }
    return true;
}

void WearPainter::paint_floor(int column, int row, const Ground& ground) {
    const Style& style = kStyles[ground.kind];
    if (ground.stones) paint_stones(column, row, ground);
    const bool is_beside = std::min({ground.west, ground.north, ground.east, ground.south}) < kFar;
    if (style.drift.reach > 0 && is_beside) paint_drift(column, row, ground);
}

void WearPainter::paint_stones(int column, int row, const Ground& ground) {
    const Style& style = kStyles[ground.kind];
    const int left = column * kTile, top = row * kTile, right_half = ground.pattern & 1, lower_half = ground.pattern >> 1;
    struct Look {
        Stones::Pixel stone;
        double tone = 0, lit = 0, shaded = 0;
        bool is_worn = false;
    } look;
    for (int y = 0; y < kTile; y++) {
        for (int x = 0; x < kTile; x++) {
            const Stones::Pixel& pixel = ground.stones->at(x + right_half * kTile, y + lower_half * kTile);
            if (pixel.stone == Stones::kJoint) continue;
            if (pixel.stone != look.stone.stone || pixel.right != look.stone.right || pixel.down != look.stone.down) {
                // Where its pattern begins tells it from the same one in others.
                const int across = column - right_half - 2 * pixel.right, down = row - lower_half - 2 * pixel.down;
                const double kind = roll(across, down, 32 + pixel.stone), bright = roll(across, down, 64 + pixel.stone) - 0.5;
                look.stone = pixel;
                look.tone = bright * 2 * style.tones;
                look.lit = style.bevel;
                look.shaded = style.bevel * 1.3;
                if (kind < style.uneven / 2) {  // it lies deep, in the shade of the others
                    look.tone = -style.tones * 1.3;
                    look.lit = -style.bevel * 2.2;
                    look.shaded = -style.bevel * 0.7;
                } else if (kind < style.uneven) {
                    look.tone = style.tones;
                    look.lit = style.bevel * 1.7;
                    look.shaded = style.bevel * 2.2;
                }
                look.is_worn = roll(across, down, 96 + pixel.stone) < style.worn;
            }
            const bool west = pixel.edges & Stones::kWest, north = pixel.edges & Stones::kNorth, east = pixel.edges & Stones::kEast,
                south = pixel.edges & Stones::kSouth;
            if (look.is_worn && (pixel.edges & Stones::kCorner)) {
                paint_.darken(left + x, top + y, 0.30);
                continue;
            }
            const double more = look.tone + (west || north ? look.lit : 0) - (east || south ? look.shaded : 0);
            if (more > 0) paint_.brighten(left + x, top + y, ground.colour, more * 1.2);
            else paint_.darken(left + x, top + y, -more);
        }
    }
}

// Sand, moss and the like. Its edge has a light side and a dark one, so that it lies on the floor.
void WearPainter::paint_drift(int column, int row, const Ground& ground) {
    const Drift& drift = kStyles[ground.kind].drift;
    constexpr int kSide = kTile + 2;
    constexpr double kFull = 0.80, kThin = 0.62;
    double depth[kSide][kSide];
    double most = 0;
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            const int at_x = std::clamp(column * kTile + x - 1, 0, columns_ * kTile - 1), at_y = std::clamp(row * kTile + y - 1, 0, rows_ * kTile - 1);
            const Ground* const there = ground_at(at_x, at_y);
            const Ground& from = there ? *there : ground;
            depth[y][x] = closeness(from, at_x, at_y, drift.reach) + (soft(at_x, at_y) - 0.5) * drift.rough;
            most = std::max(most, depth[y][x]);
        }
    }
    if (most < kThin - drift.joints) return;
    for (int y = 0; y < kTile; y++) {
        for (int x = 0; x < kTile; x++) {
            const bool is_joint = ground.stones && ground.stones->at(x + (ground.pattern & 1) * kTile, y + (ground.pattern >> 1) * kTile).stone == Stones::kJoint;
            const double here = depth[y + 1][x + 1] + (is_joint ? drift.joints : 0);
            const int at_x = column * kTile + x, at_y = row * kTile + y;
            if (here < kThin) continue;
            if (here < kFull) {
                // Single grains, or a thin film
                if (roll(at_x, at_y, 7) < (here - kThin) / (kFull - kThin)) paint_.cover(at_x, at_y, scaled(drift.body, light_), drift.most * 0.7);
                continue;
            }
            const bool ends = depth[y + 2][x + 2] < kFull, begins = depth[y][x] < kFull, high = here > 1.25 && roll(at_x / 2, at_y, 8) < 0.35;
            paint_.cover(at_x, at_y, scaled(ends ? drift.shade : begins || high ? drift.light : drift.body, light_), drift.most);
        }
    }
}

void WearPainter::paint_things(int column, int row, const Ground& ground) {
    const Style& style = kStyles[ground.kind];
    const int beside = std::min({ground.west, ground.north, ground.east, ground.south});
    if (ground.stones && roll(column, row, 10) < style.cracked) paint_crack(column, row, ground);
    if (beside <= 2 && roll(column, row, 11) < style.things.often) paint_motif(column, row, ground);
    if (ground.kind == kRuins && beside == 1 && roll(column, row, 12) < 0.07) paint_root(column, row, ground, false);
    if (ground.kind == kLair && beside == 1 && roll(column, row, 12) < 0.05) paint_root(column, row, ground, true);
    if (ground.kind == kFortress && ground.stones && roll(column, row, 13) < 0.16) paint_vein(column, row, ground);
}

// A fine line through one stone.
void WearPainter::paint_crack(int column, int row, const Ground& ground) {
    walk(column, row, ground, 14, [&](int x, int y) {
        paint_.darken(x, y, 0.28);
        paint_.brighten(x + 1, y + 1, ground.colour, 0.08);
    });
}

void WearPainter::paint_vein(int column, int row, const Ground& ground) {
    const uint32_t light = scaled(0xd8b8b0, light_);
    walk(column, row, ground, 20, [&](int x, int y) { paint_.cover(x, y, light, roll(x / 3, y / 3, 14) < 0.3 ? 0.10 : 0.24); });
}

// Goes on from a place on this tile as long as it stays on the same stone.
template <typename Draw>
void WearPainter::walk(int column, int row, const Ground& ground, int longest, Draw&& draw) {
    const auto stone_at = [&](int x, int y) -> const Stones::Pixel* {
        const Ground* const there = ground_at(x, y);
        if (!there || there->stones != ground.stones) return nullptr;
        const Stones::Pixel& pixel = there->stones->at(x % kTile + (there->pattern & 1) * kTile, y % kTile + (there->pattern >> 1) * kTile);
        return pixel.stone == Stones::kJoint ? nullptr : &pixel;
    };
    double x = column * kTile + 8 * roll(column, row, 20), y = row * kTile + 8 * roll(column, row, 21), way = 6.283 * roll(column, row, 22);
    const Stones::Pixel* const first = stone_at(static_cast<int>(x), static_cast<int>(y));
    if (!first) return;
    // First back to the edge of the stone, then through it.
    const auto is_same = [&](double at_x, double at_y) {
        const Stones::Pixel* const pixel = stone_at(static_cast<int>(at_x), static_cast<int>(at_y));
        return pixel && pixel->stone == first->stone;
    };
    for (int i = 0; i < longest && is_same(x - std::cos(way), y - std::sin(way)); i++) x -= std::cos(way), y -= std::sin(way);
    for (int i = 0; i < longest && is_same(x, y); i++) {
        draw(static_cast<int>(x), static_cast<int>(y));
        way += (roll(column + i, row, 23) - 0.5) * 1.3;
        x += std::cos(way);
        y += std::sin(way);
    }
}

void WearPainter::paint_motif(int column, int row, const Ground& ground) {
    const Things& things = kStyles[ground.kind].things;
    const Motif& motif = things.motifs[static_cast<int>(roll(column, row, 30) * things.count)];
    const int left = column * kTile + static_cast<int>(roll(column, row, 31) * 8), top = row * kTile + static_cast<int>(roll(column, row, 32) * 8);
    const bool is_mirrored = roll(column, row, 33) < 0.5;
    for (int at = 0; at < motif.width * motif.height; at++) {
        if (!ground_at(left + at % motif.width, top + at / motif.width)) return;
    }
    for (int at = 0; at < motif.width * motif.height; at++) {
        const char mark = motif.picture[at];
        const int across = at % motif.width, x = left + (is_mirrored ? motif.width - 1 - across : across), y = top + at / motif.width;
        if (mark == ',') paint_.darken(x, y, 0.35);
        else if (mark != '.') paint_.cover(x, y, scaled(things.colours[mark - '1'], light_), 0.92);
    }
}

// Grows out of the wall and over the floor, thinner and thinner. In the lair it is a crack with embers in it.
void WearPainter::paint_root(int column, int row, const Ground& ground, bool glows) {
    const int right = ground.west == 1 ? 1 : ground.east == 1 ? -1 : 0, down = ground.north == 1 ? 1 : ground.south == 1 ? -1 : 0;
    if (right == 0 && down == 0) return;
    const double length = 14 + 26 * roll(column, row, 40);
    double x = column * kTile + (right > 0 ? 0 : right < 0 ? 7 : 8 * roll(column, row, 41)), y = row * kTile + (down > 0 ? 0 : down < 0 ? 7 : 8 * roll(column, row, 41));
    double way = std::atan2(down, right) + (roll(column, row, 42) - 0.5);
    for (int i = 0; i < length; i++) {
        const int at_x = static_cast<int>(x), at_y = static_cast<int>(y);
        if (!ground_at(at_x, at_y)) return;
        const bool is_thick = i < length * 0.55;
        if (glows) {
            paint_.cover(at_x, at_y, i < length * 0.7 ? 0xff7a28 : 0xb03018, 0.95);
            paint_.cover(at_x + 1, at_y, 0x30100c, 0.55);
            paint_.cover(at_x, at_y + 1, 0x30100c, 0.55);
            paint_.cover(at_x - 1, at_y, 0x601810, 0.35);
            paint_.cover(at_x, at_y - 1, 0x601810, 0.35);
        } else {
            if (is_thick) paint_.cover(at_x, at_y + 1, scaled(0x5c4430, light_), 1);
            paint_.darken(at_x, at_y + (is_thick ? 2 : 1), 0.35);
            paint_.cover(at_x, at_y, scaled(is_thick ? 0x94744c : 0x745638, light_), 1);
        }
        way += (roll(column + i / 2, row, 43) - 0.5) * 1.1;
        x += std::cos(way);
        y += std::sin(way);
    }
}

}  // namespace beyond
