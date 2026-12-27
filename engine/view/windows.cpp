#include "view/windows.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>

#include "view/upper_storey.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr RoomWindow::Shape kShapes[] = {
    {0, 0, 0, 0, 0, 0},
    {13.2f, 7.8f, 12.4f, 2.4f, 2.4f, 4.5f},    // lattice
    {7.2f, 11.6f, 15.4f, 2.8f, 4.6f, 3.5f},    // arched
    {10.5f, 5.2f, 11.4f, 2.4f, 3.6f, 4},       // barred
    {10.4f, 9.6f, 15.0f, 2.6f, 2.4f, 4},       // stained
    {4.8f, 12.2f, 15.8f, 2.4f, 4.6f, 3},       // pointed
    {3.0f, 12.0f, 16.0f, 2.2f, 5.0f, 2.5f},    // slit
    {17, 17, 0, 3, 0, 5},                      // grate
    {34, 28, 0, 0, 0, 9},                      // broken roof
    {17, 14, 0, 0, 0, 5},                      // rift
    {12.0f, 31, -33, 2.0f, 4.0f, 4},           // tall. The last pixel of its height is two over the crown of the wall
};

// That of the Water Temple as one sees it (body_of)
constexpr RoomWindow::Shape kTempleBody{12.6f, 9.4f, 15.2f, 2.2f, 2.0f, 4};

// How the light falls, the best way first, and how broad it has to lie on a floor for that (see broad).
struct Slant {
    float across, down;
};
struct Slants {
    const Slant *first, *last;
    double least, clearly;  // so much more light there has to be in a later way
    const Slant* begin() const { return first; }
    const Slant* end() const { return last; }
};
// The late sun, and the first light of a day. The moon stands high: so its light lies right in front of a window and is not much longer than that, and
// one knows the window in it.
constexpr Slant kLow[] = {{1.9f, 2.1f}, {1.9f, 1.3f}, {1.2f, 2.1f}, {1.3f, 1.3f}, {0.7f, 1.9f}, {1.7f, 0.7f}, {0.8f, 0.9f}};
constexpr Slant kHigh[] = {{1.25f, 0.70f}, {0.92f, 0.92f}, {0.70f, 1.25f}, {0.95f, 0.50f}, {0.50f, 0.95f}};
// Through a tall one the light of a storm falls far into the hall.
constexpr Slant kStorm[] = {{0.30f, 1.00f}, {1.00f, 0.30f}, {0.70f, 0.70f}};
Slants slants_of(RoomWindow::Style style) {
    if (RoomWindow::is_tall(style)) return {std::begin(kStorm), std::end(kStorm), 0.6, 0.1};
    const bool is_moon = style == RoomWindow::kArched || style == RoomWindow::kPointed || style == RoomWindow::kSlit;
    return is_moon ? Slants{std::begin(kHigh), std::end(kHigh), 0.6, 0.1} : Slants{std::begin(kLow), std::end(kLow), 0.45, 0.15};
}

constexpr RoomWindow::Style kOnFloors[] = {
    RoomWindow::kNone, RoomWindow::kArched, RoomWindow::kNone,    RoomWindow::kBarred, RoomWindow::kNone, RoomWindow::kGrate,   RoomWindow::kNone,
    RoomWindow::kNone, RoomWindow::kBroken, RoomWindow::kStained, RoomWindow::kNone,   RoomWindow::kSlit, RoomWindow::kPointed, RoomWindow::kNone,
};
constexpr int kVillage = 6;

// What is taken of the walls: every tile of a room that shows more than a bare wall there, or lies close to a door or to a thing.
class Taken {
public:
    explicit Taken(const RoomTiles& tiles) : tiles_(tiles), marks_(static_cast<size_t>(tiles.columns * tiles.rows)) {
        using Map = RoomTiles::Map;
        for (int row = 0; row < tiles.rows; row++) {
            for (int column = 0; column < tiles.columns; column++) {
                for (const Map map : {Map::kStairs, Map::kStairsDecor, Map::kDecor, Map::kHigher, Map::kHighest}) {
                    if (tiles.at(map, column, row)) mark(column, row);
                }
            }
        }
        for (const Door& door : tiles.doors) mark({static_cast<float>(door.x), static_cast<float>(door.y), static_cast<float>(door.x + Door::kWide), static_cast<float>(door.y + Door::kWide)});
        for (const Rectangle& thing : tiles.hung) mark(thing);
        for (const Rectangle& fall : tiles.falls) mark(fall);
    }
    bool at(int column, int row) const {
        return column < 0 || row < 0 || column >= tiles_.columns || row >= tiles_.rows || marks_[static_cast<size_t>(row * tiles_.columns + column)];
    }

private:
    void mark(int column, int row) {
        if (column >= 0 && row >= 0 && column < tiles_.columns && row < tiles_.rows) marks_[static_cast<size_t>(row * tiles_.columns + column)] = 1;
    }
    // With a tile around it
    void mark(const Rectangle& part) {
        const auto tile = [](double place, double from) { return static_cast<int>(std::floor((place - from) / kTile)); };
        for (int row = tile(part.top, tiles_.y) - 1; row <= tile(part.bottom - 1, tiles_.y) + 1; row++) {
            for (int column = tile(part.left, tiles_.x) - 1; column <= tile(part.right - 1, tiles_.x) + 1; column++) mark(column, row);
        }
    }

    const RoomTiles& tiles_;
    std::vector<uint8_t> marks_;
};

// Finds free places in the walls that the sun stands behind.
class Mason {
public:
    Mason(const RoomTiles& tiles, const Walls& walls, RoomWindow::Style style) : tiles_(tiles), walls_(walls), style_(style), taken_(tiles) {
        if (RoomWindow::is_tall(style)) runs_ = find_upper_runs(walls);
        for (const bool west : {false, true}) find_pieces(west);
    }

    // For light that falls this way. Those that a room has already are given. In one picture there are at most so many.
    std::vector<RoomWindow> build(const std::vector<RoomWindow>& given, const Slant& slant, size_t most) const;
    std::vector<RoomWindow> break_ceiling(uint32_t dice) const;

private:
    // A free piece of a wall: its first tile along it, how many there are, and the row or the column of its foot, in the grid with the rim.
    struct Piece {
        bool west;
        int first, count, foot;
    };
    void find_pieces(bool west);
    bool is_between(bool west, int along, int across) const;
    bool is_free(bool west, int along, int foot) const;
    std::vector<RoomWindow> fill(const Piece& piece) const;
    bool has_storey(const RoomWindow& window) const;
    bool passes_things(const Piece& piece, const RoomWindow& window, const Slant& slant) const;
    bool is_floor(double x, double y) const;
    float veils(double x, double y) const;

    const RoomTiles& tiles_;
    const Walls& walls_;
    const RoomWindow::Style style_;
    const Taken taken_;
    std::vector<Piece> pieces_;
    std::vector<UpperStorey::Run> runs_;  // what rises over the walls of a hall
};

// Whether there is a floor on both sides of a wall. At its end a window would have no sky behind it and look like a small door into it.
bool Mason::is_between(bool west, int along, int across) const {
    const auto has_floor = [&](int way) {
        int at = along;
        while ((west ? walls_.kind(across, at) : walls_.kind(at, across)) == Walls::kHigh) at += way;
        return west ? walls_.lies(across, at) : walls_.lies(at, across);
    };
    return has_floor(-1) && has_floor(1);
}

// A bare high wall right behind a floor, and nothing of the room behind that.
bool Mason::is_free(bool west, int along, int foot) const {
    const auto tile = [&](int back) -> const Walls::Tile& { return west ? walls_.tile(foot - back, along) : walls_.tile(along, foot - back); };
    if (tile(-1).kind != Walls::kOpen) return false;
    for (int back = 0; back <= foot; back++) {
        const Walls::Tile& there = tile(back);
        if (back < Walls::kDeep && (there.kind != Walls::kHigh || !there.firm || there.door)) return false;
        if (back < walls_.depth() && taken_.at((west ? foot - back : along) - kRim, (west ? along : foot - back) - kRim)) return false;
        if (there.kind == Walls::kOpen || (back >= Walls::kDeep && there.kind == Walls::kHigh && is_between(west, along, foot - back))) return false;
    }
    return true;
}

// The widest first. Without the last tile before a corner, where the next wall leans over.
void Mason::find_pieces(bool west) {
    const size_t before = pieces_.size();
    const int feet = west ? walls_.width() : walls_.height(), length = west ? walls_.height() : walls_.width();
    const auto is_corner = [&](int along, int foot) { return (west ? walls_.kind(foot + 1, along) : walls_.kind(along, foot + 1)) != Walls::kOpen; };
    for (int foot = Walls::kDeep; foot < feet; foot++) {
        for (int along = 0; along < length; along++) {
            if (!is_free(west, along, foot)) continue;
            Piece piece{west, along, 0, foot};
            while (along < length && is_free(west, along, foot)) along++, piece.count++;
            if (is_corner(piece.first - 1, foot)) piece.first++, piece.count--;
            if (is_corner(along, foot)) piece.count--;
            pieces_.push_back(piece);
        }
    }
    std::stable_sort(pieces_.begin() + static_cast<std::ptrdiff_t>(before), pieces_.end(), [](const Piece& a, const Piece& b) { return a.count > b.count; });
}

// In the middle of a frame, or as near to it as the wall is there.
std::optional<RoomWindow> window_in(const Walls& walls, RoomWindow::Style style, WallFrame frame, bool lower, bool drawn) {
    if (!frame.hang(walls)) return std::nullopt;
    const RoomWindow::Shape &shape = shape_of(style), &body = body_of(style);
    const double upper = std::max(body.below - body.tall - body.frame, 0.0f), foot = body.below + body.tall + body.frame, half = body.half + body.frame;
    constexpr double kAside = kTile;  // so far it may move
    const double first = std::max({frame.first(upper), frame.first(foot), -kAside}) + half;
    const double last = std::min({frame.last(upper), frame.last(foot), frame.wide() + kAside}) - half;
    if (first > last) return std::nullopt;
    RoomWindow window;
    window.style = style;
    window.side = frame.side();
    window.drawn = drawn;
    window.lower = lower;
    window.along = frame.way(1, 0, 0);
    window.down = frame.way(0, 1, 0);
    window.out = frame.way(0, 0, 1);
    window.middle = frame.at(std::clamp(frame.wide() / 2, first, last), 0, 0);
    window.middle = window.at(0, shape.below, 0);
    if (!RoomWindow::is_tall(style)) return window;
    // It stands upright behind the crown.
    const RoomWindow::Way crown = window.at(0, -shape.below, 0);
    const double back = UpperStorey::kBehind + shape.deep;
    window.out = frame.side() == WallFrame::kNorth ? RoomWindow::Way{0, 1, 0} : RoomWindow::Way{1, 0, 0};
    window.down = {0, 0, -1};
    window.middle = {crown.x - window.out.x * back, crown.y - window.out.y * back, crown.z - shape.below};
    return window;
}

// How far the light from a place of its glass falls down to a floor, or to a wall that has no floor behind it. 0 if it gets to neither.
double falls_from(const Walls& walls, const RoomWindow& window, const RoomWindow::Way& from, const Slant& slant) {
    constexpr double kStep = 2, kBefore = 8, kStairs = 3;
    const double high = from.z - walls.base();
    double blocked = 0;
    for (double fallen = kStep; fallen <= high; fallen += kStep) {
        const double x = from.x + slant.across * fallen, y = from.y + slant.down * fallen;
        const double out = (x - from.x) * window.out.x + (y - from.y) * window.out.y;
        if (out <= kBefore) continue;
        if (blocked <= 0 && walls.height_at(x, y) > high - fallen + kStairs) blocked = fallen;
        const Walls::Tile& tile = walls.tile(static_cast<int>(std::floor((x - walls.x()) / kTile)), static_cast<int>(std::floor((y - walls.y()) / kTile)));
        // A wall in the south is seen from behind.
        if (tile.kind == Walls::kLow || (blocked > 0 && tile.kind == Walls::kOpen)) return 0;
    }
    return blocked > 0 ? blocked : high;
}

// The same for its middle. Nearly all the rest of it has to get there, too: beside a corner light would go through a wall.
double falls_from(const Walls& walls, const RoomWindow& window, const Slant& slant) {
    constexpr double kBeside = 0.7;
    constexpr int kLost = 1;  // of four corners
    const RoomWindow::Shape& shape = shape_of(window.style);
    const double fallen = falls_from(walls, window, window.middle, slant);
    if (fallen <= 0) return 0;
    int lost = 0;
    const double lower = RoomWindow::is_tall(window.style) ? 0 : kBeside;  // the light of its lower end lies on its sill
    for (const double across : {-kBeside, kBeside}) {
        for (const double down : {-kBeside, lower}) lost += falls_from(walls, window, window.at(across * shape.half, down * shape.tall, 0), slant) <= 0;
    }
    return lost > kLost ? 0 : fallen;
}

// A tall one goes through what rises over a wall, and over one that would hide a floor behind it nothing does.
bool Mason::has_storey(const RoomWindow& window) const {
    if (!RoomWindow::is_tall(style_)) return true;
    const bool north = window.side == WallFrame::kNorth;
    const double along = north ? window.middle.x : window.middle.y, back = (north ? window.middle.y : window.middle.x) + shape_of(style_).deep, half = shape_of(style_).half;
    return std::any_of(runs_.begin(), runs_.end(), [&](const UpperStorey::Run& run) { return run.side == window.side && std::fabs(run.at - back) < 1 && along - half > run.from && along + half < run.to; });
}

// As many as there is place for in equal steps, and a single one in the middle.
std::vector<RoomWindow> Mason::fill(const Piece& piece) const {
    constexpr double kApart = 9;
    std::vector<RoomWindow> windows;
    const double wide = shape_of(style_).tiles, count = std::max(std::round(piece.count / kApart), 1.0), step = piece.count / count;
    if (step < wide) return windows;
    for (int i = 0; i < static_cast<int>(count); i++) {
        const double along = piece.first + (i + 0.5) * step - wide / 2, back = piece.foot + 1 - walls_.depth();
        const double left = walls_.x() + (piece.west ? back : along) * kTile, top = walls_.y() + (piece.west ? along : back) * kTile;
        const WallFrame frame(piece.west ? WallFrame::kWest : WallFrame::kNorth, left, top, wide * kTile, walls_.depth() * kTile);
        const std::optional<RoomWindow> window = window_in(walls_, style_, frame, false, false);
        if (window && has_storey(*window)) windows.push_back(*window);
    }
    return windows;
}

// How broad the light of a window lies on the floor: 0 if it goes along the wall in a thin line.
double broad(const RoomWindow& window, const Slant& slant) { return (window.side == WallFrame::kWest ? slant.across : slant.down) / std::hypot(slant.across, slant.down); }

// Whether something stands or hangs beside a window where its light still goes along the wall. On a pillar it would lie in splinters.
bool Mason::passes_things(const Piece& piece, const RoomWindow& window, const Slant& slant) const {
    constexpr double kThick = 11, kBeside = 0.7;
    const double half = kBeside * shape_of(style_).half, along = piece.west ? window.middle.y - walls_.y() : window.middle.x - walls_.x();
    const double goes = piece.west ? slant.down / slant.across : slant.across / slant.down;
    const int first = static_cast<int>(std::floor((along - half) / kTile)), last = static_cast<int>(std::floor((along + half + kThick * goes) / kTile));
    for (int at = first; at <= last; at++) {
        for (int back = 0; back < walls_.depth(); back++) {
            if (taken_.at((piece.west ? piece.foot - back : at) - kRim, (piece.west ? at : piece.foot - back) - kRim)) return true;
        }
    }
    return false;
}

// Where the light of two would fall together there is only one of them.
std::vector<RoomWindow> Mason::build(const std::vector<RoomWindow>& given, const Slant& slant, size_t most) const {
    constexpr double kLightApart = 58, kAcross = 256, kDown = 168;  // the last two: nearly a picture
    const auto light_of = [&](const RoomWindow& window) {
        const double fallen = window.middle.z - walls_.base();
        return Walls::Place{window.middle.x + slant.across * fallen, window.middle.y + slant.down * fallen, 0};
    };
    std::vector<RoomWindow> all = given, built;
    for (const Piece& piece : pieces_) {
        for (RoomWindow& window : fill(piece)) {
            const Walls::Place light = light_of(window);
            bool near = false;
            size_t together = 0;
            for (const RoomWindow& other : all) {
                if (!other.sunny) continue;
                const double across = std::abs(light_of(other).x - light.x), down = std::abs(light_of(other).y - light.y);
                near = near || std::hypot(across, down) < kLightApart;
                together += across < kAcross && down < kDown;
            }
            const bool lies_well = broad(window, slant) > slants_of(style_).least && !passes_things(piece, window, slant);
            window.fallen = !near && together < most && lies_well ? falls_from(walls_, window, slant) : 0;
            window.sunny = window.fallen > 0;
            if (!window.sunny) continue;
            all.push_back(window);
            built.push_back(window);
        }
    }
    return built;
}

bool Mason::is_floor(double x, double y) const {
    const Walls::Tile& tile = walls_.tile(static_cast<int>(std::floor((x - walls_.x()) / kTile)), static_cast<int>(std::floor((y - walls_.y()) / kTile)));
    return tile.kind == Walls::kOpen && tile.inner;
}

// How much of the beam that falls there hangs before curtains and lights. From the south one sees them through it.
float Mason::veils(double x, double y) const {
    constexpr double kBehind = 96;  // so far behind it a wall is seen through its upper end
    const double half = shape_of(style_).half;
    double covered = 0;
    for (const Rectangle& thing : tiles_.hung) {
        if (thing.bottom > y + kTile || thing.bottom < y - kBehind) continue;
        covered += std::max(std::min<double>(thing.right, x + half) - std::max<double>(thing.left, x - half), 0.0);
    }
    return static_cast<float>(std::min(covered / (2 * half), 1.0));
}

// Where holes are wanted, in parts of a room without its walls. A sewer has a grate wherever a street is above it. A roof has one large hole off its middle,
// or two small ones.
struct Wish {
    double across, down, turned;
};
std::vector<Wish> wishes_of(RoomWindow::Style style, double wide, double tall, uint32_t dice) {
    std::vector<Wish> wishes;
    if (style == RoomWindow::kGrate) {
        constexpr double kAcross = 112, kDown = 128, kAside = 14;  // never exactly beside each other
        const int columns = std::max(static_cast<int>(wide / kAcross), 1), rows = std::max(static_cast<int>(tall / kDown), 1);
        for (int row = 0; row < rows; row++) {
            for (int column = 0; column < columns; column++) wishes.push_back({(column + 0.5) / columns, (row + 0.5) / rows + (columns > 1 ? (column % 2 ? kAside : -kAside) / tall : 0), 0});
        }
        return wishes;
    }
    const bool at_right = dice & 4, at_foot = dice & 8;
    const double turned = ((dice >> 4 & 7) - 3.5) * 0.1;
    if (style == RoomWindow::kBroken) return {{at_right ? 0.70 : 0.30, at_foot ? 0.62 : 0.38, turned}};
    return {{at_right ? 0.76 : 0.24, 0.28, turned}, {at_right ? 0.30 : 0.70, 0.72, kPi - turned}};
}

// Holes above the floor. One that would lie over a wall moves to the next place where it does not, and one before a curtain does if it can.
std::vector<RoomWindow> Mason::break_ceiling(uint32_t dice) const {
    constexpr double kCeiling = 118, kWalls = 5 * kTile, kFarthest = 40, kLeast = 0.80, kVeiled = 0.15;
    const RoomWindow::Shape& shape = shape_of(style_);
    const double wide = tiles_.columns * kTile - 2 * kWalls, tall = tiles_.rows * kTile - 2 * kWalls;
    const auto open = [&](double x, double y) {
        int all = 0, floor = 0;
        for (double down = -shape.tall; down <= shape.tall; down += kTile) {
            for (double across = -shape.half; across <= shape.half; across += kTile) all++, floor += is_floor(x + across, y + down);
        }
        return static_cast<double>(floor) / all;
    };
    std::vector<RoomWindow> holes;
    for (const Wish& wish : wishes_of(style_, wide, tall, dice)) {
        const double x = tiles_.x + kWalls + wish.across * wide, y = tiles_.y + kWalls + wish.down * tall;
        double best_x = 0, best_y = 0, best = 0;
        for (double far = 0; far <= kFarthest && best < 1; far += kTile) {
            for (int turn = 0; turn < 8; turn++) {
                const double there_x = x + far * std::cos(turn * 0.7854), there_y = y + far * std::sin(turn * 0.7854), much = open(there_x, there_y);
                const double value = much - kVeiled * veils(there_x, there_y);
                if (much > kLeast && value > best + 0.001) best = value, best_x = there_x, best_y = there_y;
            }
        }
        if (best_x == 0 && best_y == 0) continue;
        const bool near = std::any_of(holes.begin(), holes.end(), [&](const RoomWindow& other) { return std::hypot(other.middle.x - best_x, other.middle.y - best_y) < shape.half * 2.4; });
        if (near) continue;
        RoomWindow hole;
        hole.style = style_;
        hole.sunny = true;
        hole.veils = veils(best_x, best_y);
        hole.middle = {best_x, best_y, kCeiling};
        hole.fallen = kCeiling - walls_.base();
        hole.along = {std::cos(wish.turned), std::sin(wish.turned), 0};
        hole.down = {-std::sin(wish.turned), std::cos(wish.turned), 0};
        hole.out = {0, 0, -1};
        holes.push_back(hole);
    }
    return holes;
}

// Half of the ruins still have a whole roof.
RoomWindow::Style roof_of(uint32_t dice) { return dice & 1 ? RoomWindow::kNone : dice & 2 ? RoomWindow::kRift : RoomWindow::kBroken; }

}  // namespace

const RoomWindow::Shape& shape_of(RoomWindow::Style style) { return kShapes[style]; }
const RoomWindow::Shape& body_of(RoomWindow::Style style) { return style == RoomWindow::kStained ? kTempleBody : kShapes[style]; }

RoomWindow::Style windows_on(int floor, bool is_house) {
    if (is_house) return floor == kVillage ? RoomWindow::kLattice : RoomWindow::kNone;
    return floor >= 0 && floor < static_cast<int>(std::size(kOnFloors)) ? kOnFloors[floor] : RoomWindow::kNone;
}

uint32_t dice_of(const RoomTiles& tiles) {
    uint32_t dice = 2166136261u;
    for (const int part : {static_cast<int>(tiles.x), static_cast<int>(tiles.y), tiles.columns, tiles.rows}) dice = (dice ^ static_cast<uint32_t>(part)) * 16777619u;
    dice = (dice ^ dice >> 13) * 1540483477u;
    return dice ^ dice >> 15;
}

RoomWindows find_windows(const RoomTiles& tiles, const Relief& relief, const std::vector<Hanging>& hangings, RoomWindow::Style style, uint32_t dice) {
    RoomWindows windows;
    if (!relief.walls) return windows;
    for (const Hanging& hanging : hangings) {
        const Walls* const walls = relief.walls_of(hanging.lower);
        if (hanging.window == RoomWindow::kNone || !walls) continue;
        const WallFrame frame(hanging.side, tiles.x + hanging.column * kTile, tiles.y + hanging.row * kTile, hanging.wide, hanging.tall);
        const std::optional<RoomWindow> window = window_in(*walls, static_cast<RoomWindow::Style>(hanging.window), frame, hanging.lower, true);
        if (window) windows.all.push_back(*window);
    }
    if (style == RoomWindow::kBroken) style = roof_of(dice);
    const Mason mason(tiles, *relief.walls, style);
    if (RoomWindow::is_hole(style)) windows.all = mason.break_ceiling(dice);
    if (RoomWindow::is_hole(style)) return windows;
    // A house has the sun in one or two, and what the game has drawn is enough of it.
    constexpr size_t kInHouse = 2, kAll = 1000;
    constexpr double kLongest = 24;  // the height from which the light falls as far as the slants say. From higher up it comes steeper
    const Slants slants = slants_of(style);
    double most = -1;
    std::vector<RoomWindow> best;
    for (const Slant& way : slants) {
        const float part = RoomWindow::is_tall(style) ? 1 : static_cast<float>(std::min(kLongest / (relief.walls->high() - shape_of(style).below), 1.0));
        const Slant slant{way.across * part, way.down * part};
        std::vector<RoomWindow> all = windows.all;
        bool has_sun = false;
        for (RoomWindow& window : all) {
            const bool faces_sun = window.side == WallFrame::kNorth || window.side == WallFrame::kWest;
            window.fallen = faces_sun ? falls_from(*relief.walls_of(window.lower), window, slant) : 0;
            window.sunny = window.fallen > 0;
            has_sun = has_sun || window.sunny;
        }
        if (style != RoomWindow::kNone && (!has_sun || style != RoomWindow::kLattice)) {
            const std::vector<RoomWindow> built = mason.build(all, slant, style == RoomWindow::kLattice ? kInHouse : kAll);
            all.insert(all.end(), built.begin(), built.end());
        }
        // An earlier way is better, unless there is clearly more light in a later one. What falls steeply does not get far from the wall.
        constexpr double kFar = 2, kLittle = 0.22;
        const double far = std::min(std::hypot(way.across, way.down) / kFar, 1.0);
        double sunny = 0;
        for (const RoomWindow& window : all) sunny += window.sunny ? far * (broad(window, slant) - kLittle) : 0;
        if (sunny <= most + slants.clearly) continue;
        most = sunny;
        best = all;
        windows.across = slant.across;
        windows.down = slant.down;
    }
    windows.all = best;
    return windows;
}

}  // namespace beyond
