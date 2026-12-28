#include "view/windows.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <utility>

#include "view/openings.h"
#include "view/pilasters.h"
#include "view/upper_storey.h"
#include "view/storey_temple.h"
#include "view/wall_cracks.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr RoomWindow::Shape kShapes[] = {
    {0, 0, 0, 0, 0, 0},
    {13.2f, 7.8f, 12.4f, 2.4f, 5.0f, 4.5f},    // lattice
    {7.2f, 11.6f, 15.4f, 2.8f, 4.6f, 3.5f},    // arched
    {12.0f, 7.7f, 14.8f, 2.0f, 3.2f, 5},       // barred: from below the ledge to the next course
    {12.6f, 14.4f, 15.0f, 2.6f, 2.4f, 4},      // stained, drawn out on the floor
    {4.8f, 12.2f, 15.8f, 2.4f, 4.6f, 3},       // pointed
    {3.0f, 12.0f, 16.0f, 2.2f, 5.0f, 2.5f},    // slit
    {17, 17, 0, 3, 0, 5},                      // grate
    {34, 28, 0, 0, 0, 9},                      // broken roof
    {17, 14, 0, 0, 0, 5},                      // rift
    {12.0f, 31, -33, 2.0f, 4.0f, 4},           // tall. The last pixel of its height is two over the crown of the wall
};

// That of the Water Temple as one sees it (body_of)
constexpr RoomWindow::Shape kTempleBody{12.6f, 9.4f, 11.6f, 2.2f, 2.0f, 4};

// How the light falls, the best way first, and how broad it has to lie on a floor for that (see broad).
struct Slant {
    float across, down;
};
struct Slants {
    std::vector<Slant> ways;
    double least, clearly;  // so much more light there has to be in a later way
};
// The late sun, and the first light of a day. The moon stands high: so its light lies right in front of a window and is not much longer than that, and
// one knows the window in it.
constexpr Slant kLow[] = {{1.9f, 2.1f}, {1.9f, 1.3f}, {1.2f, 2.1f}, {1.3f, 1.3f}, {0.7f, 1.9f}, {1.7f, 0.7f}, {0.8f, 0.9f}};
constexpr Slant kHigh[] = {{1.25f, 0.70f}, {0.92f, 0.92f}, {0.70f, 1.25f}, {0.95f, 0.50f}, {0.50f, 0.95f}};
// Through a tall one the light of a storm falls far into the hall.
constexpr Slant kStorm[] = {{0.30f, 1.00f}, {1.00f, 0.30f}, {0.70f, 0.70f}};
Slants slants_of(RoomWindow::Style style) {
    const auto these = [](const auto& ways, double least, double clearly) { return Slants{std::vector<Slant>(std::begin(ways), std::end(ways)), least, clearly}; };
    if (const Opening* const opening = opening_of(style)) {
        Slants slants{{}, 0.6, 0.1};
        const float out = opening->steep(), aside = out * opening->source.aside;
        if (opening->in_north) slants.ways.push_back({aside, out});
        if (opening->in_west) slants.ways.push_back({out, aside});
        if (opening->in_east) slants.ways.push_back({-out, aside});
        return slants;
    }
    if (RoomWindow::is_tall(style)) return these(kStorm, 0.6, 0.1);
    const bool is_moon = style == RoomWindow::kArched || style == RoomWindow::kPointed || style == RoomWindow::kSlit;
    return is_moon ? these(kHigh, 0.6, 0.1) : these(kLow, 0.45, 0.15);
}

constexpr RoomWindow::Style kOnFloors[] = {
    RoomWindow::kNone, RoomWindow::kArched, RoomWindow::kNone,    RoomWindow::kNone,   RoomWindow::kNone, RoomWindow::kGrate,   RoomWindow::kNone,
    RoomWindow::kNone, RoomWindow::kBroken, RoomWindow::kStained, RoomWindow::kNone,   RoomWindow::kSlit, RoomWindow::kPointed, RoomWindow::kNone,
};
constexpr int kVillage = 6;

// What is taken of the walls: every tile of a room that shows more than a bare wall there, or lies close to a door or to a thing. Below an opening that a storey
// builds into itself may hang what wants to, like roots, but no crack.
class Taken {
public:
    Taken(const RoomTiles& tiles, bool is_above) : tiles_(tiles), marks_(static_cast<size_t>(tiles.columns * tiles.rows)) {
        using Map = RoomTiles::Map;
        for (int row = 0; row < tiles.rows; row++) {
            for (int column = 0; column < tiles.columns; column++) {
                for (const Map map : {Map::kStairs, Map::kStairsDecor, Map::kDecor, Map::kHigher, Map::kHighest}) {
                    const uint32_t tile = tiles.at(map, column, row);
                    if (tile && (!is_above || map < Map::kDecor)) mark(column, row);
                    else if (tile && is_crack(tile)) mark(tile_at(column, row));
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
    Rectangle tile_at(int column, int row) const {
        const float left = static_cast<float>(tiles_.x + column * kTile), top = static_cast<float>(tiles_.y + row * kTile), size = static_cast<float>(kTile);
        return {left, top, left + size, top + size};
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

// Finds free places in the walls that the sun stands behind: those in the north and in the west, or in the east in the morning.
class Mason {
public:
    using Side = WallFrame::Side;
    Mason(const RoomTiles& tiles, const Walls& walls, RoomWindow::Style style, double least, uint32_t dice)
        : tiles_(tiles), walls_(walls), style_(style), least_(least), dice_(dice), taken_(tiles, opening_of(style) && opening_of(style)->by_storey) {
        if (RoomWindow::is_tall(style)) runs_ = find_upper_runs(walls);
        const Opening* const opening = opening_of(style);
        if (opening && opening->between) pilasters_ = find_pilasters(tiles);
        for (const Side side : {WallFrame::kNorth, WallFrame::kWest, WallFrame::kEast}) {
            if (side != WallFrame::kEast || (opening && opening->in_east)) find_pieces(side);
        }
    }

    // For light that falls this way. Those that a room has already are given, with the way of theirs. No more than so many are built in one picture.
    std::vector<RoomWindow> build(const std::vector<RoomWindow>& given, const Slant& theirs, const Slant& slant, size_t most) const;
    std::vector<RoomWindow> break_ceiling() const;
    // An opening that lies between two pilasters throws its light straight out of the wall on which they stand: a slanting one would lie on the head of one of them.
    Slant between_pilasters(Slant slant) const {
        const bool north = slant.down > std::fabs(slant.across);
        const Side side = north ? WallFrame::kNorth : slant.across > 0 ? WallFrame::kWest : WallFrame::kEast;
        if (std::any_of(pilasters_.begin(), pilasters_.end(), [&](const Pilaster& pilaster) { return pilaster.side == side && !pilaster.lower; })) (north ? slant.across : slant.down) = 0;
        return slant;
    }

private:
    // A free piece of a wall: its first tile along it, how many there are, and the row or the column of its foot, in the grid with the rim.
    struct Piece {
        Side side;
        int first, count, foot;
    };
    struct Cell {
        int column, row;
    };
    // The tile so many steps into a wall from its foot
    static Cell cell_of(Side side, int along, int foot, int back) { return side == WallFrame::kNorth ? Cell{along, foot - back} : Cell{side == WallFrame::kWest ? foot - back : foot + back, along}; }
    void find_pieces(Side side);
    bool is_between(Side side, int along, int foot, int back) const;
    bool is_free(Side side, int along, int foot) const;
    std::vector<RoomWindow> fill(const Piece& piece) const;
    double beside_pilasters(const Piece& piece, double middle) const;
    bool has_storey(const RoomWindow& window) const;
    bool passes_things(const Piece& piece, const RoomWindow& window, const Slant& slant) const;
    bool is_floor(double x, double y) const;
    float veils(double x, double y) const;

    const RoomTiles& tiles_;
    const Walls& walls_;
    const RoomWindow::Style style_;
    const double least_;  // Slants::least
    const uint32_t dice_;
    const Taken taken_;
    std::vector<Piece> pieces_;
    std::vector<UpperStorey::Run> runs_;  // what rises over the walls of a hall
    std::vector<Pilaster> pilasters_;     // on which that stands
};

// Whether there is a floor on both sides of a wall. At its end a window would have no sky behind it and look like a small door into it.
bool Mason::is_between(Side side, int along, int foot, int back) const {
    const auto has_floor = [&](int way) {
        Cell at = cell_of(side, along, foot, back);
        while (walls_.kind(at.column, at.row) == Walls::kHigh) (side == WallFrame::kNorth ? at.column : at.row) += way;
        return walls_.lies(at.column, at.row);
    };
    return has_floor(-1) && has_floor(1);
}

// A bare high wall right behind a floor, and nothing of the room behind that.
bool Mason::is_free(Side side, int along, int foot) const {
    const Cell before = cell_of(side, along, foot, -1);
    if (walls_.tile(before.column, before.row).kind != Walls::kOpen) return false;
    for (int back = 0; back <= (side == WallFrame::kEast ? walls_.width() - 1 - foot : foot); back++) {
        const Cell at = cell_of(side, along, foot, back);
        const Walls::Tile& there = walls_.tile(at.column, at.row);
        if (back < Walls::kDeep && (there.kind != Walls::kHigh || !there.firm || there.door)) return false;
        if (back < walls_.depth() && taken_.at(at.column - kRim, at.row - kRim)) return false;
        if (there.kind == Walls::kOpen || (back >= Walls::kDeep && there.kind == Walls::kHigh && is_between(side, along, foot, back))) return false;
    }
    return true;
}

// The widest first. Without the last tile before a corner, where the next wall leans over.
void Mason::find_pieces(Side side) {
    const size_t before = pieces_.size();
    const bool is_east = side == WallFrame::kEast;
    const int feet = side == WallFrame::kNorth ? walls_.height() : walls_.width(), length = side == WallFrame::kNorth ? walls_.width() : walls_.height();
    const auto is_corner = [&](int along, int foot) {
        const Cell at = cell_of(side, along, foot, -1);
        return walls_.kind(at.column, at.row) != Walls::kOpen;
    };
    for (int foot = is_east ? 0 : Walls::kDeep; foot < (is_east ? feet - Walls::kDeep : feet); foot++) {
        for (int along = 0; along < length; along++) {
            if (!is_free(side, along, foot)) continue;
            Piece piece{side, along, 0, foot};
            while (along < length && is_free(side, along, foot)) along++, piece.count++;
            if (is_corner(piece.first - 1, foot)) piece.first++, piece.count--;
            if (is_corner(along, foot)) piece.count--;
            pieces_.push_back(piece);
        }
    }
    std::stable_sort(pieces_.begin() + static_cast<std::ptrdiff_t>(before), pieces_.end(), [](const Piece& a, const Piece& b) { return a.count > b.count; });
}

// A tall one stands upright in what rises over its wall.
void set_upright(RoomWindow& window) {
    const bool north = window.side == WallFrame::kNorth, west = window.side == WallFrame::kWest;
    window.along = north ? RoomWindow::Way{1, 0, 0} : RoomWindow::Way{0, west ? -1.0 : 1.0, 0};
    window.down = {0, 0, -1};
    window.out = north ? RoomWindow::Way{0, 1, 0} : RoomWindow::Way{west ? 1.0 : -1.0, 0, 0};
}

// In the middle of a frame, or as near to it as the wall is there.
std::optional<RoomWindow> window_in(const Walls& walls, RoomWindow::Style style, WallFrame::Side side, const RoomWindow::Flat& flat, bool lower, bool drawn) {
    WallFrame frame(side, flat.left, flat.top, flat.wide, flat.tall);
    if (!frame.hang(walls)) return std::nullopt;
    const RoomWindow::Shape &shape = shape_of(style), &body = body_of(style);
    const double upper = std::max(body.below - body.tall - body.frame, 0.0f), foot = std::max(body.below + body.tall + body.frame, 0.0f), half = body.half + body.frame;
    constexpr double kAside = kTile;  // so far it may move
    const double first = std::max({frame.first(upper), frame.first(foot), -kAside}) + half;
    const double last = std::min({frame.last(upper), frame.last(foot), frame.wide() + kAside}) - half;
    if (first > last) return std::nullopt;
    RoomWindow window;
    window.style = style;
    window.side = side;
    window.flat = flat;
    window.drawn = drawn;
    window.lower = lower;
    window.along = frame.way(1, 0, 0);
    window.down = frame.way(0, 1, 0);
    window.out = frame.way(0, 0, 1);
    window.middle = frame.at(std::clamp(frame.wide() / 2, first, last), 0, 0);
    window.middle = window.at(0, shape.below, frame.is_around() ? 1.2 : 0);
    if (!RoomWindow::is_tall(style)) return window;
    // Behind the crown
    RoomWindow::Way crown = window.at(0, -shape.below, 0);
    double back = UpperStorey::kBehind + shape.deep;
    set_upright(window);
    if (frame.is_around()) {
        // What hangs on the wall below lies before that, and the storey has a face of its own (find_upper_runs). An eye that goes around the player tells the
        // two apart by how far away they are. So the glass lies a little before that face.
        constexpr double kInto = 1;  // the wall
        Walls::Place below;
        if (!walls.find_foot(crown.x - window.out.x * kInto, crown.y - window.out.y * kInto, below)) return std::nullopt;
        const double leans = (side == WallFrame::kNorth ? walls.lean() : walls.lean_aside()) * kTile;
        const double off = (crown.x - below.x) * window.out.x + (crown.y - below.y) * window.out.y + leans;
        crown = {crown.x - window.out.x * off, crown.y - window.out.y * off, walls.base() + walls.high()};
        back -= RoomWindow::kBeforeWall;
    }
    window.middle = {crown.x - window.out.x * back, crown.y - window.out.y * back, crown.z - shape.below};
    return window;
}

// How far the light from a place of its glass falls down to a floor, or to a wall that has no floor behind it. 0 if it gets to neither.
double falls_from(const Walls& walls, const RoomWindow& window, const RoomWindow::Way& from, const Slant& slant) {
    constexpr double kStep = 2, kBefore = 8, kStairs = 3;
    const double high = from.z - walls.base();
    // Its own wall is not in the way, and a tall one stands behind the crown of that.
    const double before = kBefore + (RoomWindow::is_tall(window.style) ? UpperStorey::kBehind + static_cast<double>(shape_of(window.style).deep) : 0);
    double blocked = 0;
    for (double fallen = kStep; fallen <= high; fallen += kStep) {
        const double x = from.x + slant.across * fallen, y = from.y + slant.down * fallen;
        const double out = (x - from.x) * window.out.x + (y - from.y) * window.out.y;
        if (out <= before) continue;
        if (blocked <= 0 && walls.height_at(x, y) > high - fallen + kStairs) blocked = fallen;
        const Walls::Tile& tile = walls.tile(static_cast<int>(std::floor((x - walls.x()) / kTile)), static_cast<int>(std::floor((y - walls.y()) / kTile)));
        // A wall in the south is seen from behind.
        if (tile.kind == Walls::kLow || (blocked > 0 && tile.kind == Walls::kOpen)) return 0;
    }
    return blocked > 0 ? blocked : high;
}

// How it falls through another place of a window than its middle. The light of a lamp that stands close behind it spreads.
Slant spread_at(const RoomWindow& window, double across, double down, const Slant& slant) {
    const Opening* const opening = opening_of(window.style);
    if (!opening || !opening->source.is_near) return slant;
    const double above = static_cast<double>(opening->source.above), part = 1 / (above + down);
    return {static_cast<float>((static_cast<double>(slant.across) * above + window.along.x * across) * part), static_cast<float>((static_cast<double>(slant.down) * above + window.along.y * across) * part)};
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
        for (const double down : {-kBeside, lower}) {
            const double x = across * static_cast<double>(shape.half), y = down * static_cast<double>(shape.tall);
            lost += falls_from(walls, window, window.at(x, y, 0), spread_at(window, x, y, slant)) <= 0;
        }
    }
    return lost > kLost ? 0 : fallen;
}

// A tall one goes through what rises over a wall, and over one that would hide a floor behind it nothing does.
bool Mason::has_storey(const RoomWindow& window) const {
    if (!RoomWindow::is_tall(style_)) return true;
    const bool north = window.side == WallFrame::kNorth;
    const double along = north ? window.middle.x : window.middle.y, back = north ? window.at(0, 0, shape_of(style_).deep).y : window.at(0, 0, shape_of(style_).deep).x, half = shape_of(style_).half;
    return std::any_of(runs_.begin(), runs_.end(), [&](const UpperStorey::Run& run) { return run.side == window.side && std::fabs(run.at - back) < 1 && along - half > run.from && along + half < run.to; });
}

// Where one would lie over a pilaster it goes to the next place between two of them, or beside the last one. Along the wall, in pixels from the grid's edge
double Mason::beside_pilasters(const Piece& piece, double middle) const {
    constexpr double kPier = 5, kPast = 24;
    constexpr int kOwn = 3;  // rows or columns between their feet and that of their wall
    const double clear = shape_of(style_).half + kPier;
    std::vector<double> on;
    for (const Pilaster& pilaster : pilasters_) {
        const bool north = pilaster.side == WallFrame::kNorth;
        if (pilaster.lower || pilaster.side != piece.side || std::abs((north ? pilaster.foot_row : pilaster.foot_column) + kRim - piece.foot) > kOwn) continue;
        on.push_back(((north ? pilaster.column : pilaster.row) + kRim + Pilaster::kAlong / 2.0) * kTile);
    }
    if (std::none_of(on.begin(), on.end(), [&](double at) { return std::fabs(at - middle) < clear; })) return middle;
    std::sort(on.begin(), on.end());
    std::vector<double> places{on.front() - kPast, on.back() + kPast};
    for (size_t i = 1; i < on.size(); i++) {
        if (on[i] - on[i - 1] > 2 * clear - 1) places.push_back((on[i] + on[i - 1]) / 2);
    }
    // Of two that are as near the lot says which.
    const double wanted = middle + (dice_ & 32 ? 0.1 : -0.1), first = piece.first * kTile + clear, last = (piece.first + piece.count) * kTile - clear;
    double best = middle, least = 1000;
    for (const double place : places) {
        if (place < first || place > last || std::fabs(place - wanted) >= least) continue;
        least = std::fabs(place - wanted), best = place;
    }
    return best;
}

// As many as there is place for in equal steps, and a single one in the middle, if it does not stray.
std::vector<RoomWindow> Mason::fill(const Piece& piece) const {
    constexpr double kApart = 9;
    std::vector<RoomWindow> windows;
    const Opening* const opening = opening_of(style_);
    const double wide = shape_of(style_).tiles, count = std::max(std::round(piece.count / (opening ? static_cast<double>(opening->apart) : kApart)), 1.0), step = piece.count / count;
    if (step < wide) return windows;
    const double strays = opening ? static_cast<double>(opening->strays) * (step - wide) / 2 * (dice_ & 16 ? 1 : -1) : 0;
    for (int i = 0; i < static_cast<int>(count); i++) {
        const double along = beside_pilasters(piece, (piece.first + (i + 0.5) * step + strays) * kTile) / kTile - wide / 2, back = piece.side == WallFrame::kEast ? piece.foot : piece.foot + 1 - walls_.depth();
        const double left = walls_.x() + (piece.side == WallFrame::kNorth ? along : back) * kTile, top = walls_.y() + (piece.side == WallFrame::kNorth ? back : along) * kTile;
        const RoomWindow::Flat flat{left, top, wide * kTile, static_cast<double>(walls_.depth() * kTile)};
        const std::optional<RoomWindow> window = window_in(walls_, style_, piece.side, flat, false, false);
        if (window && has_storey(*window)) windows.push_back(*window);
    }
    return windows;
}

// How far light goes out of a wall for every pixel of height
double goes_out(WallFrame::Side side, const Slant& slant) { return side == WallFrame::kWest ? slant.across : side == WallFrame::kEast ? -slant.across : slant.down; }
// How broad the light of a window lies on the floor: 0 if it goes along the wall in a thin line.
double broad(const RoomWindow& window, const Slant& slant) { return goes_out(window.side, slant) / std::hypot(slant.across, slant.down); }

// Whether something stands or hangs beside a window where its light still goes along the wall. On a pillar it would lie in splinters.
bool Mason::passes_things(const Piece& piece, const RoomWindow& window, const Slant& slant) const {
    constexpr double kThick = 11, kBeside = 0.7;
    const bool north = piece.side == WallFrame::kNorth;
    const double half = kBeside * shape_of(style_).half, along = north ? window.middle.x - walls_.x() : window.middle.y - walls_.y();
    const double goes = static_cast<double>(north ? slant.across : slant.down) / goes_out(piece.side, slant);
    const int first = static_cast<int>(std::floor((along - half) / kTile)), last = static_cast<int>(std::floor((along + half + kThick * goes) / kTile));
    for (int at = first; at <= last; at++) {
        for (int back = 0; back < walls_.depth(); back++) {
            const Cell there = cell_of(piece.side, at, piece.foot, back);
            if (taken_.at(there.column - kRim, there.row - kRim)) return true;
        }
    }
    return false;
}

// Where the light of two would fall together there is only one of them.
std::vector<RoomWindow> Mason::build(const std::vector<RoomWindow>& given, const Slant& theirs, const Slant& slant, size_t most) const {
    constexpr double kLightApart = 58, kColoursApart = 40;  // the second between that of an opening and what falls through the coloured glass below it
    constexpr double kAcross = 256, kDown = 168;            // nearly a picture
    const auto light_of = [&](const RoomWindow& window) {
        const double fallen = window.middle.z - walls_.base();
        const Slant& way = RoomWindow::is_tall(window.style) ? slant : theirs;
        return Walls::Place{window.middle.x + way.across * fallen, window.middle.y + way.down * fallen, 0};
    };
    std::vector<RoomWindow> all = given, built;
    for (const Piece& piece : pieces_) {
        for (RoomWindow& window : fill(piece)) {
            const Walls::Place light = light_of(window);
            bool near = false;
            size_t together = 0;
            for (const RoomWindow& other : all) {
                if (!other.sunny) continue;
                const bool is_below = !RoomWindow::is_tall(other.style) && opening_of(style_);
                const double across = std::abs(light_of(other).x - light.x), down = std::abs(light_of(other).y - light.y);
                near = near || std::hypot(across, down) < (is_below ? kColoursApart : kLightApart);
                together += !is_below && across < kAcross && down < kDown;
            }
            const bool lies_well = broad(window, slant) > least_ && !passes_things(piece, window, slant);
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
std::vector<RoomWindow> Mason::break_ceiling() const {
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
    for (const Wish& wish : wishes_of(style_, wide, tall, dice_)) {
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

// These openings of a storey, which are all of one style, above the windows of the lower wall. That keeps the way of its own light.
void add(RoomWindows& windows, const std::vector<RoomWindow>& openings, const Slant& slant) {
    if (std::any_of(windows.all.begin(), windows.all.end(), [](const RoomWindow& window) { return window.sunny; })) windows.below = {windows.across, windows.down};
    windows.all.insert(windows.all.end(), openings.begin(), openings.end());
    windows.across = slant.across;
    windows.down = slant.down;
    windows.near = opening_of(openings.front().style)->near();
}

const Walls* own_wall(const Relief& relief, bool lower) {
    if (!relief.own_walls) return relief.walls_of(lower);
    return !lower || relief.tall ? relief.own_walls.get() : relief.own_below.get();
}

// The light of the lower windows falls so much further, or only half of that, if all of it gets to a floor there.
void send_further(const Relief& relief, RoomWindows& windows, float far) {
    for (const float part : {1.0f, 0.5f}) {
        const float much = 1 + (far - 1) * part;
        const Slant slant{windows.across * much, windows.down * much};
        std::vector<RoomWindow> all = windows.all;
        for (RoomWindow& window : all) window.fallen = window.sunny ? falls_from(*own_wall(relief, window.lower), window, slant) : 0;
        if (std::any_of(all.begin(), all.end(), [](const RoomWindow& window) { return window.sunny && window.fallen <= 0; })) continue;
        windows.all = all;
        windows.across = slant.across;
        windows.down = slant.down;
        return;
    }
}

constexpr size_t kAll = 1000;  // in one picture: as many as there are places for

// The first wall that has a place for one is the right one. All that are built there give their light, so nobody asks why one has none.
RoomWindows open_storey(const RoomTiles& tiles, const Walls& walls, RoomWindows windows, RoomWindow::Style style, uint32_t dice) {
    const Slants slants = slants_of(style);
    const Mason mason(tiles, walls, style, slants.least, dice);
    for (const Slant& way : slants.ways) {
        const Slant slant = mason.between_pilasters(way);
        const std::vector<RoomWindow> built = mason.build(windows.all, {windows.across, windows.down}, slant, kAll);
        if (built.empty()) continue;
        add(windows, built, slant);
        break;
    }
    return windows;
}

// Half of the ruins still have a whole roof.
RoomWindow::Style roof_of(uint32_t dice) { return dice & 1 ? RoomWindow::kNone : dice & 2 ? RoomWindow::kRift : RoomWindow::kBroken; }

// The same windows in the walls that one sees. Light that would get lost there does not fall.
void hang_again(const Relief& relief, RoomWindows& windows) {
    std::vector<RoomWindow> all;
    for (const RoomWindow& window : windows.all) {
        if (RoomWindow::is_hole(window.style)) {
            all.push_back(window);
            continue;
        }
        const Walls& walls = *relief.walls_of(window.lower);
        std::optional<RoomWindow> there = window_in(walls, window.style, window.side, window.flat, window.lower, window.drawn);
        if (!there) continue;
        const Slant way = windows.is_below(window) ? Slant{windows.below.across, windows.below.down} : Slant{windows.across, windows.down};
        there->fallen = window.sunny ? falls_from(walls, *there, way) : 0;
        there->sunny = there->fallen > 0;
        all.push_back(*there);
    }
    windows.all = std::move(all);
}

}  // namespace

const RoomWindow::Shape& shape_of(RoomWindow::Style style) {
    const Opening* const opening = opening_of(style);
    return opening ? opening->shape : kShapes[style];
}
const RoomWindow::Shape& body_of(RoomWindow::Style style) { return style == RoomWindow::kStained ? kTempleBody : shape_of(style); }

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

namespace {

RoomWindows find_own(const RoomTiles& tiles, const Relief& relief, const std::vector<Hanging>& hangings, RoomWindow::Style style, uint32_t dice) {
    RoomWindows windows;
    if (!relief.walls) return windows;
    // They are where they are in the game's own view, also for an eye that goes around the player.
    const Walls& own = relief.own_walls ? *relief.own_walls : *relief.walls;
    if (opening_of(style)) {
        // Only a long hall has room for the temple's coloured windows as well as the arches, and both kinds of light on its floor.
        const bool long_hall = style == RoomWindow::kLake && tiles.columns * kTile > 320;
        const RoomWindow::Style below = long_hall ? RoomWindow::kStained : RoomWindow::kNone;
        RoomWindows wall = find_own(tiles, relief, hangings, below, dice);
        if (long_hall) {
            // Keep the blossoms in the middle half of the north wall. Towards both ends leave the floor to the light of the lake.
            const double wide = tiles.columns * kTile, middle = tiles.x + wide / 2;
            wall.all.erase(std::remove_if(wall.all.begin(), wall.all.end(), [&](const RoomWindow& one) {
                return !one.drawn && (one.side != WallFrame::kNorth || std::fabs(one.middle.x - middle) > wide / 4);
            }), wall.all.end());
        }
        // The arches themselves come from LakePanes once the lower windows have set their axes.
        if (style == RoomWindow::kLake) {
            send_further(relief, wall, opening_of(style)->below);
            // The long hall has only a narrow walk. Keep the colours at its near edge, between the jars and the light of the arches.
            if (long_hall) {
                wall.across *= 0.84f;
                wall.down *= 0.84f;
            }
            return wall;
        }
        return open_storey(tiles, own, std::move(wall), style, dice);
    }
    for (const Hanging& hanging : hangings) {
        const Walls* const walls = own_wall(relief, hanging.lower);
        if (hanging.window == RoomWindow::kNone || !walls) continue;
        const RoomWindow::Flat flat{static_cast<double>(tiles.x + hanging.column * kTile), static_cast<double>(tiles.y + hanging.row * kTile), static_cast<double>(hanging.wide), static_cast<double>(hanging.tall)};
        std::optional<RoomWindow> window = window_in(*walls, static_cast<RoomWindow::Style>(hanging.window), hanging.side, flat, hanging.lower, true);
        // On a wall over which one looks into the room there may be none.
        if (!window && relief.own_walls) window = window_in(*relief.walls_of(hanging.lower), static_cast<RoomWindow::Style>(hanging.window), hanging.side, flat, hanging.lower, true);
        if (window) windows.all.push_back(*window);
    }
    if (style == RoomWindow::kBroken) style = roof_of(dice);
    const Slants slants = slants_of(style);
    const Mason mason(tiles, own, style, slants.least, dice);
    if (RoomWindow::is_hole(style)) windows.all = mason.break_ceiling();
    if (RoomWindow::is_hole(style)) return windows;
    // A house has the sun in one or two, and what the game has drawn is enough of it.
    constexpr size_t kInHouse = 2;
    constexpr double kLongest = 24;  // the height from which the light falls as far as the slants say. From higher up it comes steeper
    const size_t at_once = style == RoomWindow::kLattice ? kInHouse : kAll;
    double most = -1;
    std::vector<RoomWindow> best;
    for (const Slant& way : slants.ways) {
        const float part = RoomWindow::is_tall(style) ? 1 : static_cast<float>(std::min(kLongest / (own.high() - shape_of(style).below), 1.0));
        const Slant slant{way.across * part, way.down * part};
        std::vector<RoomWindow> all = windows.all;
        bool has_sun = false;
        for (RoomWindow& window : all) {
            // Once a storey shows what is above the cells of the prison, nothing but the dark is behind their gratings.
            const bool faces_sun = (window.style != RoomWindow::kBarred || style == window.style) && (window.side == WallFrame::kNorth || window.side == WallFrame::kWest);
            window.fallen = faces_sun ? falls_from(*own_wall(relief, window.lower), window, slant) : 0;
            window.sunny = window.fallen > 0;
            has_sun = has_sun || window.sunny;
        }
        if (style != RoomWindow::kNone && (!has_sun || style != RoomWindow::kLattice)) {
            const std::vector<RoomWindow> built = mason.build(all, slant, slant, at_once);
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

}  // namespace

RoomWindows find_windows(const RoomTiles& tiles, const Relief& relief, const std::vector<Hanging>& hangings, RoomWindow::Style style, uint32_t dice) {
    RoomWindows windows = find_own(tiles, relief, hangings, style, dice);
    if (relief.own_walls) hang_again(relief, windows);
    return windows;
}

namespace {

RoomWindow window_at(RoomWindow::Style style, const UpperStorey::Opening& opening) {
    RoomWindow window;
    window.style = style;
    window.side = opening.side;
    set_upright(window);
    const bool north = opening.side == WallFrame::kNorth;
    const double deep = shape_of(style).deep;
    window.middle = {(north ? opening.at : opening.across) - window.out.x * deep, (north ? opening.across : opening.at) - window.out.y * deep, opening.foot + opening.high / 2};
    return window;
}

}  // namespace

void add_soft(RoomWindows& windows, RoomWindow::Style style, const std::vector<UpperStorey::Opening>& openings) {
    windows.is_soft = windows.all.empty() && !openings.empty();
    for (const UpperStorey::Opening& one : openings) windows.all.push_back(window_at(style, one));
}

void let_in(RoomWindows& windows, const Walls& walls, RoomWindow::Style style, const std::vector<UpperStorey::Opening>& openings) {
    const Opening* const opening = opening_of(style);
    if (!opening) return;
    std::vector<RoomWindow> built;
    for (const UpperStorey::Opening& one : openings) {
        if (!one.outside) continue;
        RoomWindow window = window_at(style, one);
        if (style == RoomWindow::kLake) {
            window.pitch = static_cast<float>(2 * (one.half + TempleArch::kPier));
            window.sunny = true;
            window.fallen = window.middle.z;
        }
        built.push_back(window);
    }
    if (style == RoomWindow::kLake && !built.empty()) {
        for (RoomWindow& window : windows.all) {
            if (window.style != RoomWindow::kStained || window.side == WallFrame::kSouth) continue;
            window.sunny = true;
            window.fallen = window.middle.z;
        }
        Slant slant = slants_of(style).ways.front();
        if (walls.high() > 40) slant = {0.25f, 0.66f};
        return add(windows, built, slant);
    }
    // One light has one way. That of the first wall with one through which any gets to a floor is the right one.
    const Slants slants = slants_of(style);
    for (const Slant& slant : slants.ways) {
        bool has_sun = false;
        for (RoomWindow& window : built) {
            window.fallen = broad(window, slant) > slants.least ? falls_from(walls, window, slant) : 0;
            window.sunny = window.fallen > 0;
            has_sun = has_sun || window.sunny;
        }
        if (has_sun) return add(windows, built, slant);
    }
}

void end_at_walls(RoomWindows& windows, const Walls& walls) {
    constexpr double kStep = 2, kBefore = 1;  // so far before a wall it ends
    constexpr double kLean = kTile;           // the foot of a wall stands so far before its crown
    constexpr double kInRoom = 0.1;           // so far before the pane it begins, or the wall would hide it
    for (RoomWindow& window : windows.all) {
        if (!window.sunny || !RoomWindow::is_tall(window.style)) continue;
        const RoomWindow::Shape& shape = shape_of(window.style);
        Slant slant = windows.is_below(window) ? Slant{windows.below.across, windows.below.down} : Slant{windows.across, windows.down};
        // The lake shines into the hall from both sides, across the wall as in Shadows::throw_arch.
        if (window.pitch > 0 && window.side != WallFrame::kNorth) slant = {window.side == WallFrame::kWest ? windows.down : -windows.down, windows.across};
        const double near = windows.is_below(window) ? 0 : static_cast<double>(windows.near), out = goes_out(window.side, slant), high = window.middle.z - walls.base();
        // Its own wall is before it: it has to be over that at the crown and before it at the foot.
        const double crown = UpperStorey::kBehind + static_cast<double>(shape.deep) + kBefore, foot = crown + kLean;
        const auto passes = [&](double from, double over) { return (high - over - from / out) / (1 + near * from / out); };  // the lowest place of it whose light does
        const double lowest = std::min({static_cast<double>(shape.tall), passes(crown, walls.high() + kBefore), passes(foot, 0)});
        window.in_air.floor = static_cast<float>(walls.base());
        window.in_air.over_foot = shape.tall - static_cast<float>(lowest);
        window.in_air.begins = static_cast<float>((static_cast<double>(shape.deep) + kInRoom) / out);
        for (int edge = 0; edge < 4; edge++) {
            const double across = (edge % 2 ? 1 : -1) * static_cast<double>(shape.half), down = edge < 2 ? -static_cast<double>(shape.tall) : lowest;
            const double falls = (high - down) / (1 + near * down);
            double fallen = foot / out;
            for (; fallen < falls; fallen += kStep) {
                const double grown = 1 + near * fallen;
                const RoomWindow::Way from = window.at(across * grown, down * grown, 0);
                const double x = from.x + static_cast<double>(slant.across) * fallen, y = from.y + static_cast<double>(slant.down) * fallen, z = from.z - fallen - walls.base();
                Walls::Place there;
                if (!walls.find_foot(x, y, there)) continue;
                const double inside = std::hypot(there.x - x, there.y - y) + kBefore;
                if (inside >= kLean || z <= walls.high() * inside / kLean) break;
            }
            window.in_air.reach[edge] = static_cast<float>(std::clamp((fallen - kStep) / falls, 0.0, 1.0));
            if (fallen >= falls) window.in_air.reach[edge] = 1;
        }
    }
}

RoomWindows in_the_morning(const RoomWindows& noon, const Relief& relief) {
    RoomWindows windows{noon.all, 0, 0};
    for (RoomWindow& window : windows.all) window.fallen = 0, window.sunny = false;
    if (!relief.walls || windows.all.empty()) return windows;
    constexpr double kLongest = 24, kLittle = 0.22;  // as in find_windows
    const RoomWindow::Style style = noon.all.front().style;
    const Slants slants = slants_of(style);
    const float part = static_cast<float>(std::min(kLongest / (relief.walls->high() - shape_of(style).below), 1.0));
    double most = -slants.clearly;
    for (const Slant& way : slants.ways) {
        const Slant slant{-way.across * part, way.down * part};
        std::vector<RoomWindow> all = windows.all;
        double sunny = 0;
        for (RoomWindow& window : all) {
            const bool faces_sun = window.side == WallFrame::kNorth || window.side == WallFrame::kEast;
            window.fallen = faces_sun ? falls_from(*relief.walls_of(window.lower), window, slant) : 0;
            window.sunny = window.fallen > 0;
            sunny += window.sunny ? broad(window, slant) - kLittle : 0;
        }
        if (sunny <= std::max(most + slants.clearly, 0.0)) continue;
        most = sunny;
        windows = {all, slant.across, slant.down};
    }
    return windows;
}

}  // namespace beyond
