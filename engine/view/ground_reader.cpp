#include "view/ground_reader.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <utility>

#include "draw/tiles.h"
#include "view/free_pools.h"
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

// Blood and bones
constexpr Known kRemains[] = {{104, 0, 12, 2, Style::kNothing}, {104, 2, 8, 2, Style::kNothing}};

// A sign with horns before the door of a hall. The game has it among the decoration, but it is thin paint on the slabs.
constexpr Known kSigns[] = {{52, 0, 4, 2, Style::kNothing}};

// The ends of the curtains before the golden shop. They have bodies (golden_shop.cpp), and below those the ground goes on.
constexpr Known kStoodOn[] = {{14, 88, 1, 1, Style::kNothing}, {17, 88, 1, 1, Style::kNothing}};

// Stones that lie alone: their tiles, in pixels from there the middle of each and half its size, and its colour in the drawing.
struct Single {
    uint8_t left, top, width, height, ground;
    float x, y, wide, tall;
    uint32_t colour;
};
constexpr Single kSingles[] = {
    {32, 80, 1, 1, Style::kSteps, 4.5f, 3.5f, 3.4f, 3.4f, 0x5d967a}, {32, 82, 1, 1, Style::kSteps, 4, 4, 3.7f, 3.7f, 0x659f80},
    {33, 80, 2, 2, Style::kSteps, 8, 8, 7.4f, 7.2f, 0xacb67e},       {30, 82, 2, 1, Style::kSteps, 8, 5, 7.2f, 2.9f, 0x9c9965},
    {30, 83, 2, 1, Style::kSteps, 8, 3.1f, 7.2f, 2.9f, 0x9c9965},    {15, 80, 2, 1, Style::kDoorstep, 8, 3.7f, 7.4f, 3.4f, 0x94d094},
    {15, 88, 2, 1, Style::kDoorstep, 8, 3.7f, 7.4f, 3.4f, 0x94d094},
};
// The slabs of the village's garden paths. Each has an upper and a lower half, which also lie alone.
constexpr Single kSlab = {30, 82, 2, 2, Style::kSteps, 8, 8, 7.3f, 6.5f, 0x9c9965};
template <typename Rectangles>
auto find_in(const Rectangles& all, int column, int row) {
    return std::find_if(std::begin(all), std::end(all), [&](const auto& one) { return column >= one.left && column < one.left + one.width && row >= one.top && row < one.top + one.height; });
}

template <typename Rectangles>
bool is_in(const Rectangles& all, uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber);
    return find_in(all, number % Sheet::kColumns, number / Sheet::kColumns) != std::end(all);
}
bool is_sign(uint32_t tile) { return is_in(kSigns, tile); }
bool is_remains(uint32_t tile) { return is_in(kRemains, tile) || is_sign(tile); }
bool is_single_stone(uint32_t tile) { return is_in(kSingles, tile); }

constexpr uint32_t rgb(uint32_t colour) { return (colour >> 16 & 0xff) | (colour & 0xff00) | (colour & 0xff) << 16; }  // red lowest

// The stones of a pattern: where the middle of each lies from the pattern's corner, and its outline.
struct Pattern {
    static constexpr int kMost = 32;
    uint32_t tile = 0;  // its first one
    std::unique_ptr<const Stones> stones;
    std::vector<GroundPlan::Stone> each;
    std::vector<uint32_t> seen;  // for every tile a bit for each stone of the pattern that begins there
    // Which stones lie on each of its tiles, and in the pattern how many patterns further left and up each of them begins
    struct Part {
        uint8_t stone;
        int8_t right, down;
    };
    std::vector<Part> parts[4];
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
    for (int at = 0; at < kSide * kSide; at++) {
        const Stones::Pixel& pixel = pattern.stones->at(at % kSide, at / kSide);
        if (pixel.stone == Stones::kJoint || pixel.stone >= pattern.each.size() || pixel.stone >= Pattern::kMost) continue;
        std::vector<Pattern::Part>& parts = pattern.parts[at / kSide / kTile * 2 + at % kSide / kTile];
        const Pattern::Part part{static_cast<uint8_t>(pixel.stone), static_cast<int8_t>(pixel.right), static_cast<int8_t>(pixel.down)};
        if (std::none_of(parts.begin(), parts.end(), [&](const Pattern::Part& other) { return other.stone == part.stone && other.right == part.right && other.down == part.down; })) parts.push_back(part);
    }
    return pattern;
}

// A tile of the sheet as ground. A room has thousands of tiles and some dozens of different ones.
struct Drawn {
    GroundTile what;
    bool is_known = false;
    bool is_remains = false;     // it lies on the ground
    bool is_full = false;        // nothing below it is seen, and it is ground of one kind
    int darkest = 1 << 20, brightest = 0;  // GroundPlan::bright_of
    uint32_t pixels[kTile * kTile] = {};
};

}  // namespace

// Reads the maps of one floor, one after the other.
class GroundReader::Maps {
public:
    Maps(const Sheet& sheet, const TilePictures& pictures, GroundPlan& ground) : sheet_(sheet), pictures_(pictures), ground_(ground) {}

    // Some rows of tiles. False if there are no more.
    bool read(const RoomTiles& tiles, bool upper) {
        constexpr int kRows = 12;
        if (next_ >= kMaps * tiles.rows) return false;
        if (next_ == 0) pools_ = FreePools::kinds(tiles, upper);
        const int which = next_ / tiles.rows, first = next_ % tiles.rows, end = std::min(first + kRows, tiles.rows);
        const RoomTiles::Map map = map_of(which, upper);
        for (int row = first; row < end; row++) {
            for (int column = 0; column < tiles.columns; column++) {
                if (ground_.is_hidden(column, row)) continue;
                const uint32_t tile = tile_at(tiles, map, column, row);
                if (!tile || is_pool(tile, column, row)) continue;
                if (is_single_stone(tile)) add_single(tiles, map, tile, column, row);
                else if (which < kPaved || is_sign(tile)) read_tile(tile, column, row, tiles.is_outdoors);
            }
        }
        next_ += end - first;
        return true;
    }
    bool found() const { return found_; }

    // The first stones of the next rooms: nobody sees them from here, but those at the border end halfway to them.
    void read_beyond(const RoomTiles& tiles, bool upper) {
        constexpr int kReach = 3;  // tiles. No stone goes further.
        for (int which = 0; which < kMaps; which++) {
            const RoomTiles::Map map = map_of(which, upper);
            for (int row = -kReach; row < tiles.rows + kReach; row++) {
                for (int column = -kReach; column < tiles.columns + kReach; column++) {
                    if (column == 0 && row >= 0 && row < tiles.rows) column = tiles.columns;
                    const uint32_t tile = tile_at(tiles, map, column, row);
                    if (is_single_stone(tile)) add_single(tiles, map, tile, column, row);
                    else if (which < kPaved) add_stones(tile, ground_tile(tile), column, row);
                }
            }
        }
    }

    void find_bare(const RoomTiles& tiles, bool upper, const std::vector<PropCell>& props) {
        using Map = RoomTiles::Map;
        constexpr Map kOverUpper[] = {Map::kStairs, Map::kStairsDecor, Map::kWalls, Map::kDecor}, kOverLower[] = {Map::kWallsLower, Map::kDecorLower};
        ground_.bare.resize(static_cast<size_t>(tiles.columns * tiles.rows));
        ground_.most.resize(ground_.bare.size());
        for (int at = 0; at < tiles.columns * tiles.rows; at++) {
            const int column = at % tiles.columns, row = at / tiles.columns;
            // What nobody sees is ground if there is any floor. So nobody else paints it, either.
            const int pixels = ground_.is_hidden(column, row) ? (tiles.at(upper ? Map::kFloor : Map::kFloorLower, column, row) ? kTile * kTile : 0) : count_ground(column, row);
            if (pixels <= kTile * kTile / 2) continue;
            // What stands there as a body is no part of the picture of its floor (rooms.cpp).
            const auto is_body = [&](Map map) {
                const size_t place = static_cast<size_t>(RoomTiles::plane_of(map) * tiles.columns * tiles.rows + at);
                return place < props.size() && (props[place].shows_prop(map) || props[place].shows_upon(map) || props[place].shows_hung(map));
            };
            const auto is_empty = [&](Map map) {
                const uint32_t tile = tiles.at(map, column, row);
                return tile == 0 || is_part_of_ground(tile) || is_pool(tile, column, row) || is_body(map);
            };
            const auto is_thin = [&](Map map) { return is_empty(map) || sheet_.matter(tiles.at(map, column, row)) == Matter::kNone; };
            const auto all = [&](const auto& test) {
                return upper ? std::all_of(std::begin(kOverUpper), std::end(kOverUpper), test) : std::all_of(std::begin(kOverLower), std::end(kOverLower), test);
            };
            ground_.most[static_cast<size_t>(at)] = all(is_thin);
            ground_.bare[static_cast<size_t>(at)] = pixels == kTile * kTile && all(is_empty);
        }
    }

private:
    // The floors come first. On the other two are only stones that lie alone.
    static constexpr int kMaps = 4, kPaved = 2;
    static RoomTiles::Map map_of(int which, bool upper) {
        using Map = RoomTiles::Map;
        constexpr Map kLower[kMaps] = {Map::kFloorLower, Map::kWaterLower, Map::kWallsLower, Map::kDecorLower}, kUpper[kMaps] = {Map::kFloor, Map::kWater, Map::kWalls, Map::kDecor};
        return upper ? kUpper[which] : kLower[which];
    }

    // The floor goes on below liquids that have run onto it.
    bool is_pool(uint32_t tile, int column, int row) const {
        return Sheet::liquid(tile) != Liquid::kNone && pools_[static_cast<size_t>(row * ground_.columns + column)] == FreePools::kFree;
    }

    uint32_t tile_at(const RoomTiles& tiles, int map, int column, int row) const {
        const uint32_t tile = tiles.at(map, column, row);
        if (map >= RoomTiles::kPropMaps) return ground_below(tile);
        // The floor beside scenery goes on below it (rooms.cpp).
        const auto is_prop = [&](uint32_t other) { return sheet_.prop(other, Sheet::kFloor).shape != Prop::kFlat; };
        if (!tile || !is_prop(tile)) return tile;
        const int near = is_prop(tiles.at(map, column - 1, row)) ? 1 : -1;
        for (int far = 2; far <= 8; far += 2) {
            for (const int side : {near, -near}) {
                const uint32_t beside = tiles.at(map, column + side * far, row);
                if (beside && !is_prop(beside)) return beside;
            }
        }
        return 0;
    }

    int count_ground(int column, int row) const {
        int pixels = 0;
        for (int line = 0; line < kTile; line++) {
            const uint8_t* const own = &ground_.grounds[static_cast<size_t>((row * kTile + line) * ground_.width() + column * kTile)];
            for (int x = 0; x < kTile; x++) pixels += own[x] != Style::kNothing;
        }
        return pixels;
    }

    void look_at(uint32_t tile, bool outdoors, Drawn& drawn) const {
        drawn.is_known = true;
        GroundTile& what = drawn.what = Sheet::liquid(tile) != Liquid::kNone ? GroundTile() : ground_tile(tile);
        if (what.ground != Style::kSpikes && pictures_.moves(tile)) what = GroundTile();
        // Under the sky it is that of a garden.
        if (what.ground == Style::kClay && outdoors) what.ground = Style::kGarden;
        drawn.is_remains = is_remains(tile);
        uint8_t hands[kTile * kTile] = {}, maps[kTile * kTile] = {};
        std::fill(std::begin(drawn.pixels), std::end(drawn.pixels), 0u);
        pictures_.lay(tile, Matter::kNone, 0, drawn.pixels, hands, maps, kTile);
        // Where it runs over a joint its paint is so thin that it counts as nothing elsewhere.
        for (int at = 0; at < kTile * kTile && is_sign(tile); at++) drawn.pixels[at] = pictures_.pixel(tile, at % kTile, at / kTile);
        drawn.darkest = 1 << 20, drawn.brightest = 0;
        for (const uint32_t pixel : drawn.pixels) {
            if (pixel) drawn.darkest = std::min(drawn.darkest, GroundPlan::bright_of(pixel)), drawn.brightest = std::max(drawn.brightest, GroundPlan::bright_of(pixel));
        }
        drawn.is_full = !drawn.is_remains && what.ground != Style::kTrodden && std::find(std::begin(drawn.pixels), std::end(drawn.pixels), 0u) == std::end(drawn.pixels);
    }

    void read_tile(uint32_t tile, int column, int row, bool outdoors) {
        // Few are turned around, blood for example.
        const uint32_t number = tile & kTileNumber;
        if (number >= known_.size()) known_.resize(number + 1, -1);
        if (tile != number || known_[number] < 0) {
            if (tile == number) known_[number] = static_cast<int16_t>(all_.size());
            if (tile == number || all_.empty()) all_.emplace_back();
            look_at(tile, outdoors, tile == number ? all_.back() : turned_);
        }
        const Drawn& drawn = tile == number ? all_[static_cast<size_t>(known_[number])] : turned_;
        GroundTile what = drawn.what;
        const size_t corner = static_cast<size_t>(row * kTile * ground_.width() + column * kTile), stride = static_cast<size_t>(ground_.width());
        if (drawn.is_full) {
            for (size_t line = 0; line < kTile; line++) {
                std::copy_n(drawn.pixels + line * kTile, kTile, ground_.drawn.begin() + static_cast<ptrdiff_t>(corner + line * stride));
                std::fill_n(ground_.grounds.begin() + static_cast<ptrdiff_t>(corner + line * stride), kTile, what.ground);
            }
        } else {
            read_pixels(drawn, corner, stride);
        }
        if (what.ground == Style::kNothing) return;
        found_ = true;
        ground_.keeps = std::max(ground_.keeps, style_of(what.ground).keeps);
        const Style::Carries& carries = style_of(what.ground).carries;
        if (carries.things + carries.flames > ground_.carries.things + ground_.carries.flames) ground_.carries = carries;
        GroundPlan::Kind& kind = ground_.kinds[what.ground];
        kind.is_there = true;
        kind.phase = static_cast<uint8_t>((column & 1) | (row & 1) << 1) ^ pattern_at(what, column, row);
        kind.darkest = std::min(kind.darkest, drawn.darkest), kind.brightest = std::max(kind.brightest, drawn.brightest);
        add_stones(tile, what, column, row);
    }

    // A single tile has one half of its pattern in every second column and row.
    static uint8_t pattern_at(const GroundTile& what, int column, int row) { return what.is_alone ? static_cast<uint8_t>((column & 1) | (row & 1) << 1) : what.pattern; }

    void read_pixels(const Drawn& drawn, size_t corner, size_t stride) {
        if (drawn.is_remains) ground_.upon.resize(ground_.grounds.size());
        for (size_t at = 0; at < kTile * kTile; at++) {
            if (!drawn.pixels[at]) continue;
            const size_t place = corner + at / kTile * stride + at % kTile;
            if (drawn.is_remains && ground_.grounds[place] != Style::kNothing) {
                ground_.upon[place] = drawn.pixels[at];
                continue;
            }
            uint8_t ground = drawn.what.ground;
            // The edges of a path show the soil beside it, or what else is there: the clay of a cave, the rock of a mine.
            constexpr uint32_t kSoils[] = {0x5a3831, 0x734942, 0x4a3029};
            const uint32_t colour = drawn.pixels[at] & 0xffffff;
            if (ground == Style::kTrodden && std::any_of(std::begin(kSoils), std::end(kSoils), [&](uint32_t soil) { return rgb(soil) == colour; })) {
                if (ground_.grounds[place] != Style::kNothing) continue;
                ground = Style::kGarden;
                ground_.kinds[ground].is_there = true;
            }
            ground_.drawn[place] = drawn.pixels[at];
            ground_.grounds[place] = ground;
        }
    }

    // At its first tile
    void add_single(const RoomTiles& tiles, int map, uint32_t tile, int column, int row) {
        const auto is_at = [](uint32_t there, int left, int top) { return static_cast<int>(there & kTileNumber) == top * Sheet::kColumns + left; };
        if (is_at(tile, kSlab.left, kSlab.top + 1) && is_at(tile_at(tiles, map, column, row - 1), kSlab.left, kSlab.top)) return;
        if (is_at(tile, kSlab.left, kSlab.top) && is_at(tile_at(tiles, map, column, row + 1), kSlab.left, kSlab.top + 1)) return lay(kSlab, column, row);
        for (const Single& single : kSingles) {
            if (is_at(tile, single.left, single.top)) lay(single, column, row);
        }
    }

    void lay(const Single& single, int column, int row) {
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

    // Those that the drawing shows on this tile, unless they are there already.
    void add_stones(uint32_t tile, const GroundTile& what, int column, int row) {
        const Style::Way way = style_of(what.ground).laying.way;
        if (!what.has_stones || way == Style::kCourses || way == Style::kScaly) return;
        const uint8_t place = pattern_at(what, column, row);
        const uint32_t first = what.is_alone ? tile : tile - (place & 1u) - (place >> 1) * static_cast<uint32_t>(Sheet::kColumns);
        auto known = std::find_if(patterns_.begin(), patterns_.end(), [&](const Pattern& other) { return other.tile == first; });
        if (known == patterns_.end()) known = patterns_.insert(known, make_pattern(pictures_, first, what));
        const int stride = ground_.columns + 2 * kMargin;
        if (known->seen.empty()) known->seen.resize(static_cast<size_t>(stride * (ground_.rows + 2 * kMargin)));
        for (const Pattern::Part& part : known->parts[place]) {
            const int across = column - (place & 1) - 2 * part.right, down = row - (place >> 1) - 2 * part.down;
            uint32_t& seen = known->seen[static_cast<size_t>((down + kMargin) * stride + across + kMargin)];
            if (seen >> part.stone & 1) continue;
            seen |= 1u << part.stone;
            GroundPlan::Stone stone = known->each[part.stone];
            const float left = static_cast<float>(across * kTile), top = static_cast<float>(down * kTile);
            stone.x += left;
            stone.y += top;
            for (int i = 0; i < stone.corners; i++) stone.corner_x[i] += left, stone.corner_y[i] += top;
            ground_.stones.push_back(stone);
        }
    }

    static constexpr int kMargin = 7;  // tiles around the room in which a pattern may begin
    const Sheet& sheet_;
    const TilePictures& pictures_;
    GroundPlan& ground_;
    std::vector<Pattern> patterns_;
    std::vector<Drawn> all_;       // that have been seen here,
    std::vector<int16_t> known_;   // where each lies there, by its number, or -1,
    Drawn turned_;                 // and the last one that is turned around
    std::vector<uint8_t> pools_;   // FreePools::Kind of every tile
    int next_ = 0;                 // row, of all maps
    bool found_ = false;
};

namespace {

// Floors go on below walls and below other floors, over a whole room mostly. What nobody can see there needs no paint, and that is more than half of
// it all. A few tiles are kept around whatever is open: so far one sees below the edge of the upper floor (walls.h), and into a wall that breaks open.
std::vector<uint8_t> find_hidden(const CellGrid& grid, int columns, int rows, bool upper) {
    constexpr int kReach = 4;
    std::vector<uint8_t> hidden(static_cast<size_t>(columns * rows), 1);
    bool any = false;
    for (int row = -kRim; row < rows + kRim; row++) {
        for (int column = -kRim; column < columns + kRim; column++) {
            const unsigned cell = grid.cell(column + kRim, row + kRim);
            const bool is_open = cell & kCellWay || (upper ? !(cell & kCellWall) : cell & (kCellRagged | kCellWater) || !(cell & (kCellWall | kCellCover)));
            if (!is_open) continue;
            const int left = std::max(column - kReach, 0), right = std::min(column + kReach + 1, columns);
            for (int y = std::max(row - kReach, 0); y < std::min(row + kReach + 1, rows) && left < right; y++) std::fill_n(hidden.begin() + y * columns + left, right - left, uint8_t{0});
        }
    }
    for (const uint8_t one : hidden) any = any || one;
    if (!any) hidden.clear();
    return hidden;
}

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
            return {ground, style_of(ground).sort == Style::kStones || style_of(ground).laying.way == Style::kDrawn, pattern};
        }
        if (column == 111 && part == 2) return {static_cast<uint8_t>(Style::kCloths + area)};
        if (column == 110 && part == 4) return {static_cast<uint8_t>(Style::kHems + area)};
    }
    const Known* const known = find_in(kKnown, column, row);
    if (known == std::end(kKnown)) return {};
    return {known->ground, known->has_stones, static_cast<uint8_t>(((column - known->left) & 1) | ((row - known->top) & 1) << 1), known->is_alone};
}

bool is_part_of_ground(uint32_t tile) { return is_single_stone(tile) || is_sign(tile) || is_in(kStoodOn, tile); }

uint64_t mark_of_ground(const RoomTiles& tiles) {
    using Map = RoomTiles::Map;
    uint64_t mark = 1;
    for (const Map map : {Map::kFloorLower, Map::kWaterLower, Map::kDecorLower, Map::kFloor, Map::kWater, Map::kDecor}) {
        const bool is_decor = map == Map::kDecorLower || map == Map::kDecor;
        for (int at = 0; at < tiles.columns * tiles.rows; at++) {
            // Whatever is no ground hides it, one like the other.
            const uint32_t there = tiles.at(map, at % tiles.columns, at / tiles.columns), tile = map >= RoomTiles::kPropMaps ? ground_below(there) : there;
            const uint32_t what = !tile ? 0 : is_decor ? is_single_stone(tile) || is_sign(tile) : is_remains(tile) ? Style::kKinds + tile : 1 + ground_tile(tile).ground;
            mark = (mark ^ what) * 0x100000001b3;
        }
    }
    return mark;
}

GroundPlan read_ground(const Sheet& sheet, const TilePictures& pictures, const RoomTiles& tiles, const RoomCells& cells, bool upper, int number) {
    GroundReader reader(sheet, pictures, cells, upper, number);
    while (reader.step(tiles)) {}
    return reader.take();
}

GroundReader::GroundReader(const Sheet& sheet, const TilePictures& pictures, const RoomCells& cells, bool upper, int number)
    : cells_(cells), upper_(upper), maps_(std::make_unique<Maps>(sheet, pictures, ground_)) {
    ground_.number = ground_.whole = number;
    ground_.lower = !upper;
}

GroundReader::~GroundReader() = default;

bool GroundReader::step(const RoomTiles& tiles) {
    switch (stage_) {
        case kStart:
            ground_.columns = tiles.columns;
            ground_.rows = tiles.rows;
            if (tiles.is_outdoors) ground_.left = static_cast<int>(tiles.x), ground_.top = static_cast<int>(tiles.y), ground_.whole = 0;
            else ground_.hidden = find_hidden(cells_.grid, tiles.columns, tiles.rows, upper_);
            // Below most rooms lies a whole floor that nobody ever sees.
            if (!ground_.hidden.empty() && std::find(ground_.hidden.begin(), ground_.hidden.end(), 0) == ground_.hidden.end()) return stage_ = kNothing, true;
            ground_.drawn.resize(static_cast<size_t>(ground_.width() * ground_.height()));
            ground_.grounds.resize(ground_.drawn.size());
            break;
        case kMaps:
            if (maps_->read(tiles, upper_)) return true;
            if (!maps_->found()) return stage_ = kNothing, true;
            break;
        case kBare: maps_->find_bare(tiles, upper_, cells_.props); break;
        case kStones:
            sort_stones();
            if (tiles.is_outdoors) maps_->read_beyond(tiles, upper_);
            break;
        case kAround:
            find_around(tiles);
            if (tiles.is_outdoors) fray_streets(tiles, ground_);
            break;
        default: return false;
    }
    stage_++;
    return true;
}

GroundPlan GroundReader::take() { return stage_ == kNothing ? GroundPlan() : std::move(ground_); }

// One floor can lie over another. Of the lower one only what is seen stays.
void GroundReader::sort_stones() {
    std::vector<GroundPlan::Stone>& stones = ground_.stones;
    // The middle of one at the edge of the room may lie outside.
    const auto lies_over = [&](const GroundPlan::Stone& stone) {
        return ground_.ground(std::clamp(static_cast<int>(std::floor(stone.x)), 0, ground_.width() - 1), std::clamp(static_cast<int>(std::floor(stone.y)), 0, ground_.height() - 1));
    };
    const auto is_hidden = [&](const GroundPlan::Stone& stone) {
        if (Style::is_laid(stone.ground)) return false;
        const uint8_t there = lies_over(stone);
        return style_of(there).sort == Style::kStones && there != stone.ground && !style_of(there).laying.whole;
    };
    stones.erase(std::remove_if(stones.begin(), stones.end(), is_hidden), stones.end());
    // So does a path over the rock of the mines. All other stones in it have been sunk into the earth.
    for (GroundPlan::Stone& stone : stones) stone.covered = lies_over(stone) == Style::kTrodden && !style_of(stone.ground).outdoors;
}

// Lava, rails, walls and doors
void GroundReader::find_around(const RoomTiles& tiles) {
    const auto find = [&](RoomTiles::Map map, const auto& test, std::vector<uint8_t>& found) {
        for (int at = 0; at < tiles.columns * tiles.rows; at++) found.push_back(test(tiles.at(map, at % tiles.columns, at / tiles.columns)));
        if (std::find(found.begin(), found.end(), 1) == found.end()) found.clear();
    };
    // Lava lies in holes of the lower floor.
    if (!upper_) find(RoomTiles::kLava, [](uint32_t tile) { return tile != 0; }, ground_.fire);
    find(upper_ ? RoomTiles::kWater : RoomTiles::kWaterLower, [](uint32_t tile) { return is_in(kRails, tile); }, ground_.rails);
    const CellGrid& grid = cells_.grid;
    if (upper_ && ground_.kinds[Style::kScales].is_there) {
        for (int at = 0; at < tiles.columns * tiles.rows; at++) ground_.drops.push_back((grid.cell(at % tiles.columns + kRim, at / tiles.columns + kRim) & kCellRagged) != 0);
    }
    ground_.walls.resize(static_cast<size_t>((tiles.columns + 2) * (tiles.rows + 2)));
    ground_.ways.resize(ground_.walls.size());
    const unsigned bits = upper_ ? kCellWall : kCellWall | kCellUnder | kCellCover;
    for (int row = -1; row <= tiles.rows; row++) {
        for (int column = -1; column <= tiles.columns; column++) ground_.walls[ground_.around(column, row)] = (grid.cell(column + kRim, row + kRim) & bits) != 0;
    }
    for (const Doorway& door : cells_.doorways) {
        for (int at = 0; at < door.columns() * door.rows(); at++) {
            const int column = door.column + at % door.columns(), row = door.row + at / door.columns();
            if (column < -1 || row < -1 || column > tiles.columns || row > tiles.rows) continue;
            ground_.walls[ground_.around(column, row)] = 0;
            ground_.ways[ground_.around(column, row)] = 1;
        }
    }
    for (const Rectangle& chest : tiles.chests) {
        const int column = static_cast<int>(std::floor(((chest.left + chest.right) / 2 - static_cast<float>(tiles.x)) / kTile)), row = static_cast<int>(std::floor((chest.bottom - static_cast<float>(tiles.y)) / kTile));
        const bool is_here = column >= 0 && row >= 0 && column < tiles.columns && row < tiles.rows && !ground_.walls[ground_.around(column, row)];
        if (is_here && ground_.grounds[static_cast<size_t>((row * tiles.columns * kTile + column) * kTile)] != Style::kNothing) ground_.goals.push_back({row * tiles.columns + column});
    }
}

}  // namespace beyond
