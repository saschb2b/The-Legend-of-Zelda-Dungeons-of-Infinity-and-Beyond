#include "view/ground_reader.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <utility>

#include "draw/tiles.h"
#include "view/growth.h"
#include "view/paving.h"

namespace beyond {

namespace {

using Style = GroundStyle;

// The four floors of every area: two for the upper storey and two for the lower one, by turns (paving.h).
constexpr int kFloorsLeft = 42, kFloorsTop = 4, kKindRows = 6, kFloors = 4;
constexpr uint8_t kAreaFloors[Style::kAreas][kFloors] = {
    {Style::kCastle, Style::kCastle, Style::kRose, Style::kRose}, {Style::kCellar, Style::kCellar, Style::kCellar, Style::kCellar},
    {Style::kPrison, Style::kPrison, Style::kDungeon, Style::kDungeon}, {Style::kWoven, Style::kWoven, Style::kWoven, Style::kWoven},
    {Style::kSewers, Style::kSewers, Style::kDrains, Style::kDrains}, {Style::kBoards, Style::kClay, Style::kBoards, Style::kClay},
    {Style::kDunes, Style::kDunes, Style::kTiles, Style::kTiles}, {Style::kRuins, Style::kRuins, Style::kGreyRuins, Style::kGreyRuins},
    {Style::kChevrons, Style::kShells, Style::kShells, Style::kShells}, {Style::kGravel, Style::kRock, Style::kGravel, Style::kRock},
    {Style::kBasalt, Style::kBasalt, Style::kVeined, Style::kVeined}, {Style::kMarble, Style::kMarble, Style::kInlaid, Style::kInlaid},
};

// Other rectangles of the sheet that are ground.
struct Known {
    uint8_t left, top, width, height, ground;
    bool has_stones = false, is_alone = false;
};
constexpr Known kKnown[] = {
    {30, 80, 2, 2, Style::kPavement, true}, {32, 83, 1, 1, Style::kCobbled, true, true}, {35, 76, 5, 5, Style::kTrodden}, {16, 1, 1, 1, Style::kRug}, {15, 0, 3, 3, Style::kRugHem},
    {52, 2, 2, 2, Style::kPlates, true}, {1, 2, 2, 2, Style::kPotPlate, true}, {9, 0, 2, 2, Style::kButton, true}, {135, 88, 2, 2, Style::kScales, true}, {20, 0, 4, 2, Style::kSpikes},
    // Our own, where game/additions.txt puts them
    {24, 95, 16, 1, Style::kArcadeHem}, {24, 96, 60, 3, Style::kArcade}, {0, 99, 76, 1, Style::kArcade}, {44, 94, 2, 2, Style::kWaxed, true},
};

// The rails of the mines
constexpr Known kRails[] = {{122, 76, 6, 4, Style::kNothing}};

// Blood and bones, and those in the desert, which lie on the map of the walls
constexpr Known kBuried[] = {{42, 82, 4, 4, Style::kNothing}}, kRemains[] = {{104, 0, 12, 2, Style::kNothing}, {104, 2, 8, 2, Style::kNothing}, kBuried[0]};

// Stones that lie alone: their tiles, in pixels from there the middle of each and half its size, and its colour in the drawing.
struct Single {
    uint8_t left, top, width, height, ground;
    float x, y, wide, tall;
    uint32_t colour;
};
constexpr Single kSingles[] = {
    {32, 80, 1, 1, Style::kSteps, 4.5f, 3.5f, 3.4f, 3.4f, 0x5d967a}, {32, 82, 1, 1, Style::kSteps, 4, 4, 3.7f, 3.7f, 0x659f80},
    {33, 80, 2, 2, Style::kSteps, 8, 8, 7.4f, 7.2f, 0xacb67e},       {30, 82, 2, 1, Style::kSteps, 8, 5, 7.2f, 2.9f, 0x9c9965},
    {30, 83, 2, 1, Style::kSteps, 8, 3.1f, 7.2f, 2.9f, 0x9c9965},    {15, 80, 2, 1, Style::kDoorstep, 8, 3.7f, 7.4f, 3.4f, 0x649c80},
};
template <typename Rectangles>
auto find_in(const Rectangles& all, int column, int row) {
    return std::find_if(std::begin(all), std::end(all), [&](const auto& one) { return column >= one.left && column < one.left + one.width && row >= one.top && row < one.top + one.height; });
}

template <typename Rectangles>
bool is_in(const Rectangles& all, uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber);
    return find_in(all, number % Sheet::kColumns, number / Sheet::kColumns) != std::end(all);
}
bool is_remains(uint32_t tile) { return is_in(kRemains, tile); }
bool is_single_stone(uint32_t tile) { return is_in(kSingles, tile); }

constexpr uint32_t rgb(uint32_t colour) { return (colour >> 16 & 0xff) | (colour & 0xff00) | (colour & 0xff) << 16; }  // red lowest

// The stones of a pattern: where the middle of each lies from the pattern's corner, and its outline.
struct Pattern {
    uint32_t tile = 0;  // its first one
    std::unique_ptr<const Stones> stones;
    std::vector<GroundPlan::Stone> each;
    std::vector<uint32_t> seen;  // for every tile a bit for each stone of the pattern that begins there
};

// The outline of all pixels of a stone, which has no hollows, with as few corners as show its shape.
void find_outline(std::vector<std::pair<float, float>> points, GroundPlan::Stone& stone) {
    std::sort(points.begin(), points.end());
    std::vector<std::pair<float, float>> hull(points.size() * 2);
    const auto turn = [&](size_t count, const std::pair<float, float>& next) {
        const auto &a = hull[count - 2], &b = hull[count - 1];
        return (b.first - a.first) * (next.second - a.second) - (b.second - a.second) * (next.first - a.first);
    };
    size_t count = 0;
    for (const auto& point : points) {
        while (count >= 2 && turn(count, point) <= 0) count--;
        hull[count++] = point;
    }
    for (size_t i = points.size() - 1, first = count + 1; i-- > 0;) {
        while (count >= first && turn(count, points[i]) <= 0) count--;
        hull[count++] = points[i];
    }
    hull.resize(count - 1);
    const auto corner_size = [&](size_t i) {
        const auto &a = hull[(i + hull.size() - 1) % hull.size()], &b = hull[i], &c = hull[(i + 1) % hull.size()];
        return std::fabs((b.first - a.first) * (c.second - a.second) - (b.second - a.second) * (c.first - a.first)) / 2;
    };
    constexpr float kSmall = 1.1f;
    while (hull.size() > 4) {
        size_t least = 0;
        for (size_t i = 1; i < hull.size(); i++) {
            if (corner_size(i) < corner_size(least)) least = i;
        }
        if (corner_size(least) > kSmall && hull.size() <= GroundPlan::Stone::kMost) break;
        hull.erase(hull.begin() + static_cast<ptrdiff_t>(least));
    }
    stone.corners = static_cast<int>(hull.size());
    for (size_t i = 0; i < hull.size(); i++) {
        stone.corner_x[i] = hull[i].first;
        stone.corner_y[i] = hull[i].second;
    }
}

Pattern make_pattern(const TilePictures& pictures, uint32_t first, const GroundTile& tile) {
    constexpr int kSide = Stones::kSide;
    uint32_t pixels[kSide * kSide] = {};
    uint8_t hands[kSide * kSide] = {}, maps[kSide * kSide] = {};
    for (int i = 0; i < 4; i++) {
        const int place = i / 2 * kTile * kSide + i % 2 * kTile;
        pictures.lay(tile.is_alone ? first : first + static_cast<uint32_t>(i % 2 + i / 2 * Sheet::kColumns), Matter::kNone, 0, pixels + place, hands + place, maps + place, kSide);
    }
    Pattern pattern;
    pattern.tile = first;
    FloorPattern floor;
    if (find_floor(static_cast<int>(first) % Sheet::kColumns, static_cast<int>(first) / Sheet::kColumns, floor) && floor.paving) {
        pattern.stones = std::make_unique<const Stones>(*floor.paving);
    } else {
        // What is darkest there are the joints, or what is brightest.
        uint32_t joint = pixels[0];
        const auto bright = [&](uint32_t colour) { return ((colour & 255) * 3 + (colour >> 8 & 255) * 6 + (colour >> 16 & 255)) ^ (tile.is_alone ? 0xffffu : 0u); };
        for (const uint32_t pixel : pixels) joint = bright(pixel) < bright(joint) ? pixel : joint;
        Paving paving{};
        for (int at = 0; at < kSide * kSide; at++) {
            if (pixels[at] == joint) paving.joints[at / kSide] = static_cast<uint16_t>(paving.joints[at / kSide] | 1 << (kSide - 1 - at % kSide));
        }
        pattern.stones = std::make_unique<const Stones>(paving);
    }
    for (int number = 0; number < pattern.stones->count(); number++) {
        GroundPlan::Stone stone;
        stone.ground = tile.ground;
        std::vector<std::pair<float, float>> points;
        uint32_t sum[3] = {}, count = 0;
        for (int at = 0; at < kSide * kSide; at++) {
            const Stones::Pixel& pixel = pattern.stones->at(at % kSide, at / kSide);
            if (pixel.stone != number) continue;
            const float x = static_cast<float>(at % kSide + pixel.right * kSide), y = static_cast<float>(at / kSide + pixel.down * kSide);
            for (int i = 0; i < 4; i++) points.emplace_back(x + static_cast<float>(i % 2), y + static_cast<float>(i / 2));
            stone.x += x + 0.5f;
            stone.y += y + 0.5f;
            for (int i = 0; i < 3; i++) sum[i] += pixels[at] >> (8 * i) & 255;
            count++;
        }
        if (count == 0) continue;
        stone.x /= static_cast<float>(count);
        stone.y /= static_cast<float>(count);
        stone.colour = sum[0] / count | sum[1] / count << 8 | sum[2] / count << 16;
        find_outline(std::move(points), stone);
        pattern.each.push_back(stone);
    }
    return pattern;
}

// Reads one floor, map by map.
class Reader {
public:
    Reader(const Sheet& sheet, const TilePictures& pictures, const RoomTiles& tiles, GroundPlan& ground) : sheet_(sheet), pictures_(pictures), tiles_(tiles), ground_(ground) {}

    void read(bool upper) {
        using Map = RoomTiles::Map;
        const Map floor = upper ? Map::kFloor : Map::kFloorLower, water = upper ? Map::kWater : Map::kWaterLower;
        for (const Map map : {floor, water, upper ? Map::kWalls : Map::kWallsLower, upper ? Map::kDecor : Map::kDecorLower}) {
            for (int at = 0; at < tiles_.columns * tiles_.rows; at++) {
                const int column = at % tiles_.columns, row = at / tiles_.columns;
                const uint32_t tile = tile_at(map, column, row);
                if (is_single_stone(tile)) add_single(tile, column, row);
                else if (tile && (map == floor || map == water || is_part_of_ground(tile))) read_tile(tile, column, row);
            }
        }
    }
    bool found() const { return found_; }

    void find_bare(bool upper, const std::vector<PropCell>& props) {
        using Map = RoomTiles::Map;
        constexpr Map kOverUpper[] = {Map::kStairs, Map::kStairsDecor, Map::kWalls, Map::kDecor}, kOverLower[] = {Map::kWallsLower, Map::kDecorLower};
        ground_.bare.resize(static_cast<size_t>(tiles_.columns * tiles_.rows));
        ground_.most.resize(ground_.bare.size());
        for (int at = 0; at < tiles_.columns * tiles_.rows; at++) {
            const int column = at % tiles_.columns, row = at / tiles_.columns;
            int pixels = 0;
            for (int i = 0; i < kTile * kTile; i++) pixels += ground_.ground(column * kTile + i % kTile, row * kTile + i / kTile) != Style::kNothing;
            // What stands there as a body is no part of the picture of its floor (rooms.cpp).
            const auto is_body = [&](Map map) {
                const size_t place = static_cast<size_t>(RoomTiles::plane_of(map) * tiles_.columns * tiles_.rows + at);
                return place < props.size() && (props[place].shows_prop(map) || props[place].shows_upon(map) || props[place].shows_hung(map));
            };
            const auto is_empty = [&](Map map) { return tiles_.at(map, column, row) == 0 || is_part_of_ground(tiles_.at(map, column, row)) || is_body(map); };
            const auto is_thin = [&](Map map) { return is_empty(map) || sheet_.matter(tiles_.at(map, column, row)) == Matter::kNone; };
            const auto all = [&](const auto& test) {
                return upper ? std::all_of(std::begin(kOverUpper), std::end(kOverUpper), test) : std::all_of(std::begin(kOverLower), std::end(kOverLower), test);
            };
            ground_.bare[static_cast<size_t>(at)] = pixels == kTile * kTile && all(is_empty);
            ground_.most[static_cast<size_t>(at)] = pixels > kTile * kTile / 2 && all(is_thin);
        }
    }

private:
    uint32_t tile_at(int map, int column, int row) const {
        const uint32_t tile = tiles_.at(map, column, row);
        if (map >= RoomTiles::kPropMaps) return ground_below(tile);
        // The floor beside scenery goes on below it (rooms.cpp).
        const auto is_prop = [&](uint32_t other) { return sheet_.prop(other, Sheet::kFloor).shape != Prop::kFlat; };
        if (!tile || !is_prop(tile)) return tile;
        const int near = is_prop(tiles_.at(map, column - 1, row)) ? 1 : -1;
        for (int far = 2; far <= 8; far += 2) {
            for (const int side : {near, -near}) {
                const uint32_t beside = tiles_.at(map, column + side * far, row);
                if (beside && !is_prop(beside)) return beside;
            }
        }
        return 0;
    }

    void read_tile(uint32_t tile, int column, int row) {
        GroundTile what = Sheet::liquid(tile) != Liquid::kNone ? GroundTile() : ground_tile(tile);
        if (what.ground != Style::kSpikes && pictures_.moves(tile)) what = GroundTile();
        const bool lies_on_it = is_remains(tile);
        if (lies_on_it) ground_.upon.resize(ground_.grounds.size());
        // Under the sky it is that of a garden.
        if (what.ground == Style::kClay && tiles_.is_outdoors) what.ground = Style::kGarden;
        uint32_t pixels[kTile * kTile] = {};
        uint8_t hands[kTile * kTile] = {}, maps[kTile * kTile] = {};
        pictures_.lay(tile, Matter::kNone, 0, pixels, hands, maps, kTile);
        for (int at = 0; at < kTile * kTile; at++) {
            if (!pixels[at]) continue;
            const size_t place = static_cast<size_t>((row * kTile + at / kTile) * ground_.width() + column * kTile + at % kTile);
            if (lies_on_it && ground_.grounds[place] != Style::kNothing) {
                ground_.upon[place] = pixels[at];
                continue;
            }
            uint8_t ground = what.ground;
            // The edges of a path show the soil beside it, or what else is there: the clay of a cave, the rock of a mine.
            constexpr uint32_t kSoils[] = {0x5a3831, 0x734942, 0x4a3029};
            const uint32_t colour = pixels[at] & 0xffffff;
            if (ground == Style::kTrodden && std::any_of(std::begin(kSoils), std::end(kSoils), [&](uint32_t soil) { return rgb(soil) == colour; })) {
                if (ground_.grounds[place] != Style::kNothing) continue;
                ground = Style::kGarden;
            }
            ground_.drawn[place] = pixels[at];
            ground_.grounds[place] = ground;
        }
        if (what.ground == Style::kNothing) return;
        found_ = true;
        ground_.keeps = std::max(ground_.keeps, style_of(what.ground).keeps);
        // A single tile has one half of its pattern in every second column and row.
        if (what.is_alone) what.pattern = static_cast<uint8_t>((column & 1) | (row & 1) << 1);
        ground_.phases[what.ground] = static_cast<uint8_t>((column & 1) | (row & 1) << 1) ^ what.pattern;
        const Style::Way way = style_of(what.ground).laying.way;
        if (what.has_stones && way != Style::kCourses && way != Style::kScaly) add_stones(tile, what, column, row);
    }

    // At its first tile
    void add_single(uint32_t tile, int column, int row) {
        const int left = static_cast<int>(tile & kTileNumber) % Sheet::kColumns, top = static_cast<int>(tile & kTileNumber) / Sheet::kColumns;
        for (const Single& single : kSingles) {
            if (single.left != left || single.top != top) continue;
            GroundPlan::Stone stone;
            stone.ground = single.ground;
            stone.colour = single.colour >> 16 | (single.colour & 0xff00) | (single.colour & 255) << 16;
            stone.x = static_cast<float>(column * kTile) + single.x;
            stone.y = static_cast<float>(row * kTile) + single.y;
            // Eight corners, between a box and an oval
            for (const auto& [across, down] : {std::pair(-0.55f, -1.0f), {0.55f, -1.0f}, {1.0f, -0.5f}, {1.0f, 0.5f}, {0.55f, 1.0f}, {-0.55f, 1.0f}, {-1.0f, 0.5f}, {-1.0f, -0.5f}}) {
                stone.corner_x[stone.corners] = stone.x + across * single.wide;
                stone.corner_y[stone.corners++] = stone.y + down * single.tall;
            }
            ground_.stones.push_back(stone);
        }
    }

    // Those that lie on this tile, unless they are there already.
    void add_stones(uint32_t tile, const GroundTile& what, int column, int row) {
        const uint32_t first = what.is_alone ? tile : tile - (what.pattern & 1u) - (what.pattern >> 1) * static_cast<uint32_t>(Sheet::kColumns);
        auto known = std::find_if(patterns_.begin(), patterns_.end(), [&](const Pattern& other) { return other.tile == first; });
        if (known == patterns_.end()) known = patterns_.insert(known, make_pattern(pictures_, first, what));
        const int stride = ground_.columns + 2 * kMargin;
        for (int at = 0; at < kTile * kTile; at++) {
            const Stones::Pixel& pixel = known->stones->at(at % kTile + (what.pattern & 1) * kTile, at / kTile + (what.pattern >> 1) * kTile);
            if (pixel.stone == Stones::kJoint || pixel.stone >= known->each.size() || pixel.stone >= kMostInPattern) continue;
            const int across = column - (what.pattern & 1) - 2 * pixel.right, down = row - (what.pattern >> 1) - 2 * pixel.down;
            if (known->seen.empty()) known->seen.resize(static_cast<size_t>(stride * (ground_.rows + 2 * kMargin)));
            uint32_t& seen = known->seen[static_cast<size_t>((down + kMargin) * stride + across + kMargin)];
            if (seen >> pixel.stone & 1) continue;
            seen |= 1u << pixel.stone;
            GroundPlan::Stone stone = known->each[pixel.stone];
            const float left = static_cast<float>(across * kTile), top = static_cast<float>(down * kTile);
            stone.x += left;
            stone.y += top;
            for (int i = 0; i < stone.corners; i++) stone.corner_x[i] += left, stone.corner_y[i] += top;
            ground_.stones.push_back(stone);
        }
    }

    static constexpr int kMargin = 4, kMostInPattern = 32;
    const Sheet& sheet_;
    const TilePictures& pictures_;
    const RoomTiles& tiles_;
    GroundPlan& ground_;
    std::vector<Pattern> patterns_;
    bool found_ = false;
};

}  // namespace

GroundTile ground_tile(uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns, row = number / Sheet::kColumns;
    if (tile != static_cast<uint32_t>(number)) return {};
    const int line = row - kFloorsTop, area = line / kKindRows, part = line % kKindRows;
    const uint8_t pattern = static_cast<uint8_t>((column & 1) | (part & 1) << 1);
    if (line >= 0 && area < Style::kAreas) {
        if (column >= kFloorsLeft && column < kFloorsLeft + 2 * kFloors) {
            if (part >= 2) return {static_cast<uint8_t>(Style::kKerbs + area)};
            const uint8_t ground = kAreaFloors[area][(column - kFloorsLeft) / 2];
            return {ground, style_of(ground).sort == Style::kStones, pattern};
        }
        if (column == 111 && part == 2) return {static_cast<uint8_t>(Style::kCloths + area)};
        if (column == 110 && part == 4) return {static_cast<uint8_t>(Style::kHems + area)};
    }
    const Known* const known = find_in(kKnown, column, row);
    if (known == std::end(kKnown)) return {};
    return {known->ground, known->has_stones, static_cast<uint8_t>(((column - known->left) & 1) | ((row - known->top) & 1) << 1), known->is_alone};
}

bool is_part_of_ground(uint32_t tile) { return is_single_stone(tile) || is_in(kBuried, tile); }

uint64_t mark_of_ground(const RoomTiles& tiles) {
    using Map = RoomTiles::Map;
    uint64_t mark = 1;
    for (const Map map : {Map::kFloorLower, Map::kWaterLower, Map::kDecorLower, Map::kFloor, Map::kWater, Map::kDecor}) {
        const bool is_decor = map == Map::kDecorLower || map == Map::kDecor;
        for (int at = 0; at < tiles.columns * tiles.rows; at++) {
            // Whatever is no ground hides it, one like the other.
            const uint32_t there = tiles.at(map, at % tiles.columns, at / tiles.columns), tile = map >= RoomTiles::kPropMaps ? ground_below(there) : there;
            const uint32_t what = !tile ? 0 : is_decor ? is_single_stone(tile) : is_remains(tile) ? Style::kKinds + tile : 1 + ground_tile(tile).ground;
            mark = (mark ^ what) * 0x100000001b3;
        }
    }
    return mark;
}

GroundPlan read_ground(const Sheet& sheet, const TilePictures& pictures, const RoomTiles& tiles, const RoomCells& cells, bool upper, int number) {
    GroundPlan ground;
    ground.columns = tiles.columns;
    ground.rows = tiles.rows;
    ground.number = number;
    ground.lower = !upper;
    ground.drawn.resize(static_cast<size_t>(ground.width() * ground.height()));
    ground.grounds.resize(ground.drawn.size());
    Reader reader(sheet, pictures, tiles, ground);
    reader.read(upper);
    if (!reader.found()) return {};
    reader.find_bare(upper, cells.props);
    // One floor can lie over another. Of the lower one only what is seen stays.
    const auto lies_over = [&](const GroundPlan::Stone& stone) { return ground.ground(static_cast<int>(std::floor(stone.x)), static_cast<int>(std::floor(stone.y))); };
    const auto is_hidden = [&](const GroundPlan::Stone& stone) {
        if (stone.ground == Style::kSteps || stone.ground == Style::kDoorstep) return false;
        const uint8_t there = lies_over(stone);
        return style_of(there).sort == Style::kStones && there != stone.ground && !style_of(there).laying.whole;
    };
    ground.stones.erase(std::remove_if(ground.stones.begin(), ground.stones.end(), is_hidden), ground.stones.end());
    // So does a path over the rock of the mines. All other stones in it have been sunk into the earth.
    for (GroundPlan::Stone& stone : ground.stones) stone.covered = lies_over(stone) == Style::kTrodden && !style_of(stone.ground).outdoors;
    const auto find = [&](RoomTiles::Map map, const auto& test, std::vector<uint8_t>& found) {
        for (int at = 0; at < tiles.columns * tiles.rows; at++) found.push_back(test(tiles.at(map, at % tiles.columns, at / tiles.columns)));
        if (std::find(found.begin(), found.end(), 1) == found.end()) found.clear();
    };
    // Lava lies in holes of the lower floor.
    if (!upper) find(RoomTiles::kLava, [](uint32_t tile) { return tile != 0; }, ground.fire);
    find(upper ? RoomTiles::kWater : RoomTiles::kWaterLower, [](uint32_t tile) { return is_in(kRails, tile); }, ground.rails);
    const CellGrid& grid = cells.grid;
    ground.walls.resize(static_cast<size_t>((tiles.columns + 2) * (tiles.rows + 2)));
    ground.ways.resize(ground.walls.size());
    const unsigned bits = upper ? kCellWall : kCellWall | kCellUnder | kCellCover;
    for (int row = -1; row <= tiles.rows; row++) {
        for (int column = -1; column <= tiles.columns; column++) ground.walls[ground.around(column, row)] = (grid.cell(column + kRim, row + kRim) & bits) != 0;
    }
    for (const Doorway& door : cells.doorways) {
        for (int at = 0; at < door.columns() * door.rows(); at++) {
            const int column = door.column + at % door.columns(), row = door.row + at / door.columns();
            if (column < -1 || row < -1 || column > tiles.columns || row > tiles.rows) continue;
            ground.walls[ground.around(column, row)] = 0;
            ground.ways[ground.around(column, row)] = 1;
        }
    }
    return ground;
}

}  // namespace beyond
