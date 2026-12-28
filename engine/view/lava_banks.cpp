#include "view/lava_banks.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/room_cells.h"
#include "view/wall_courses.h"
#include "view/walls.h"

namespace beyond {

static_assert(LavaPit::kBank == Walls::kDeep * kTile);

std::vector<LavaPit> find_lava_pits(const RoomTiles& tiles, const CellGrid& grid) {
    constexpr int kDeep = Walls::kDeep;
    std::vector<LavaPit> pits;
    if (!has_lumps(grid.wall_kind)) return pits;
    const auto is_lava = [&](int column, int row) { return column >= 0 && row >= 0 && column < tiles.columns && row < tiles.rows && tiles.at(RoomTiles::kLava, column, row) != 0; };
    // Whether it is lava all over, and rock of the lower floor all around it, with nothing on that.
    const auto is_pit = [&](int left, int top, int right, int bottom) {
        for (int row = top - kDeep; row < bottom + kDeep; row++) {
            for (int column = left - kDeep; column < right + kDeep; column++) {
                if (row >= top && row < bottom && column >= left && column < right) {
                    if (!is_lava(column, row)) return false;
                } else if (column < 0 || row < 0 || column >= tiles.columns || row >= tiles.rows || is_lava(column, row) ||
                           (grid.cell(column + kRim, row + kRim) & (kCellUnder | kCellWall | kCellCover | kCellRagged | kCellWay)) != kCellUnder) {
                    return false;
                }
            }
        }
        return true;
    };
    for (int row = 0; row < tiles.rows; row++) {
        for (int column = 0; column < tiles.columns; column++) {
            if (!is_lava(column, row) || is_lava(column - 1, row) || is_lava(column, row - 1)) continue;
            int right = column, bottom = row;
            while (is_lava(right, row)) right++;
            while (is_lava(column, bottom)) bottom++;
            if (is_pit(column, row, right, bottom)) pits.push_back({tiles.x + column * kTile, tiles.y + row * kTile, tiles.x + right * kTile, tiles.y + bottom * kTile});
        }
    }
    return pits;
}

namespace {

constexpr double kDepth = kLowerFloor - kLavaFloor;

// A boulder on that slope: its middle and half of its width.
struct Rock {
    double x, y, wide;
};

double far_from(const LavaPit& pit, double x, double y) { return std::hypot(std::max({pit.left - x, x - pit.right, 0.0}), std::max({pit.top - y, y - pit.bottom, 0.0})); }

// They lie as they have fallen, large ones and small ones beside each other, nowhere in a row. Some reach over the lava and some over the floor, so no line leads around it.
class Scattered {
public:
    explicit Scattered(const LavaPit& pit) : pit_(pit), seed_(static_cast<int>(pit.left) * 7 + static_cast<int>(pit.top)) {
        // One in each corner of the lava, or that would be a basin.
        for (const double x : {pit.left, pit.right}) {
            for (const double y : {pit.top, pit.bottom}) {
                const double wide = between(8.5, 11.5), away = 0.71 * (wide - between(7, 9.5));
                put({x + (x == pit.left ? -away : away), y + (y == pit.top ? -away : away), wide}, 0);
            }
        }
        const double wide = pit.right - pit.left, high = pit.bottom - pit.top;
        for (const bool at_floor : {false, true}) {
            const double more = at_floor ? kBank : 0;
            for (int side = 0; side < 4; side++) line_up(side, -more, (side < 2 ? wide : high) + more, at_floor);
        }
        fill(5.4, 9, 4.5, 0.70);
        fill(3.4, 5.2, 2.4, 0.62);
        for (const double away : {0.0, kBank}) {
            for (int side = 0; side < 4; side++) close(side, away, -away, (side < 2 ? wide : high) + away);
        }
    }
    const std::vector<Rock>& rocks() const { return rocks_; }

private:
    static constexpr double kBank = LavaPit::kBank;
    double roll() { return chance(seed_, ++rolls_, 71); }
    double between(double least, double most) { return least + (most - least) * roll(); }
    double any_size() {
        const double which = roll();
        return which < 0.30 ? between(3.8, 5.2) : which < 0.66 ? between(5.4, 7.4) : between(7.8, 10.2);
    }
    // A place so far along one side of the lava, the northern, southern, western and eastern one, and so far away from it
    Rock at(int side, double along, double away, double wide) const {
        switch (side) {
            case 0: return {pit_.left + along, pit_.top - away, wide};
            case 1: return {pit_.left + along, pit_.bottom + away, wide};
            case 2: return {pit_.left - away, pit_.top + along, wide};
            default: return {pit_.right + away, pit_.top + along, wide};
        }
    }
    void put(const Rock& rock, double apart) {
        if (std::none_of(rocks_.begin(), rocks_.end(), [&](const Rock& other) { return std::hypot(rock.x - other.x, rock.y - other.y) < apart * (rock.wide + other.wide); })) rocks_.push_back(rock);
    }
    // Along the edge of the lava or of the floor. That of the lava has bays, and where rock has slid into it further ones lie before the first.
    void line_up(int side, double from, double to, bool at_floor) {
        const double begin = between(0, 6.283), often = 6.283 / between(38, 54);
        for (double along = from + between(0, 5); along < to;) {
            const double wide = any_size(), slid = at_floor ? 0 : std::sin(begin + along * often), over = at_floor ? wide * between(0.22, 0.42) : wide * between(0.0, 0.36) + 3.5 * std::max(slid, 0.0);
            along += 0.72 * wide;
            const double in = at_floor ? wide - over : 0;  // no further than that around a corner
            put(at(side, std::clamp(along, from + in, to - in), at_floor ? kBank - in : wide - over, wide), 0.6);
            if (slid > 0.5) put(at(side, along + between(-3, 3), -between(1.5, 4.5), between(3.6, 5)), 0.5);
            along += 0.72 * wide;
        }
    }
    void fill(double least, double most, double every, double apart) {
        const double left = pit_.left - kBank, top = pit_.top - kBank, right = pit_.right + kBank, bottom = pit_.bottom + kBank;
        for (double row = top; row < bottom; row += every) {
            for (double column = left; column < right; column += every) {
                const Rock rock{column + between(0, every), row + between(0, every), between(least, most)};
                const double away = pit_.from_lava(rock.x, rock.y);
                if (away > std::max(rock.wide - 4, 1.0) && away < kBank - rock.wide + 2.5) put(rock, apart);
            }
        }
    }
    // Where a longer piece of such an edge is still seen there lies one more.
    void close(int side, double away, double from, double to) {
        constexpr double kStep = 1.5, kFew = 4;
        const auto is_open = [&](double along) {
            const Rock there = at(side, along, away, 0);
            return std::none_of(rocks_.begin(), rocks_.end(), [&](const Rock& rock) { return std::hypot(rock.x - there.x, rock.y - there.y) < 0.86 * rock.wide; });
        };
        for (double along = from; along <= to; along += kStep) {
            const double begin = along;
            while (along <= to && is_open(along)) along += kStep;
            if (along - begin < kFew) continue;
            const double wide = std::clamp((along - begin) * 0.62, 3.6, 7.5), over = wide * between(0.25, 0.4);
            rocks_.push_back(at(side, (begin + along - kStep) / 2, away > 0 ? away + over - wide : wide - over, wide));
        }
    }

    const LavaPit& pit_;
    int seed_, rolls_ = 0;
    std::vector<Rock> rocks_;
};

// How it lies there: on the slope, but more level than that, a large one higher, and none exactly as deep as the next.
WallCourses::Boulder lie(const LavaPit& pit, const Rock& rock) {
    constexpr double kLevel = 0.5, kUneven = 4.6, kSunk = 0.55, kTall = 1.05;
    const int x = static_cast<int>(rock.x * 3), y = static_cast<int>(rock.y * 3);
    const double far = far_from(pit, rock.x, rock.y), part = std::clamp(far / LavaPit::kBank, 0.0, 1.0), steep = part > 0 && part < 1 ? kLevel * kDepth / LavaPit::kBank / std::max(far, 0.01) : 0;
    const double out_x = rock.x < pit.left ? rock.x - pit.left : std::max(rock.x - pit.right, 0.0), out_y = rock.y < pit.top ? rock.y - pit.top : std::max(rock.y - pit.bottom, 0.0);
    const double uneven = kUneven * (chance(x, y, 60) - 0.5) * (part < 1 ? 1 : 0.4), longer = 0.86 + 0.28 * chance(x, y, 61);
    const double tilt_x = 0.3 * (chance(x, y, 62) - 0.5), tilt_y = 0.3 * (chance(x, y, 63) - 0.5);
    WallCourses::Boulder made{};
    made.along = rock.x, made.back = -rock.y;
    made.wide = rock.wide * longer, made.deep = rock.wide / longer;
    // At the edge of the floor none stands high over that: there are rails, and whoever walks along them.
    const double top = std::min(kLavaFloor + kDepth * part + uneven + (kTall - kSunk) * rock.wide, kLowerFloor + 0.6 + 1.8 * chance(x, y, 65));
    made.low = std::max(top - kTall * rock.wide, kLavaFloor - 0.5), made.high = top - made.low;
    made.open = 0.86 + 0.14 * part;
    made.row = std::clamp(static_cast<int>(part * 1.4 + 1.6 * chance(x, y, 64)), 0, 2);
    made.burnt = true;
    made.seed = x * 31 + y;
    made.tilts_along = out_x * steep + tilt_x, made.tilts_back = -(out_y * steep + tilt_y);
    return made;
}

}  // namespace

void lay_lava_banks(const WallCourses& courses, const CellGrid& grid, int first, int last, std::vector<Corner>& corners) {
    constexpr double kAll = 64, kUnder = 0.4;  // so far a bank may reach into the corners, and so far under the one that it meets there
    constexpr double kToViewer[] = {0.559, 0.829};
    const double from = grid.y + first * kTile, to = grid.y + last * kTile;
    WallCourses::Run bank;
    bank.part = WallPart::kLower;
    bank.storey = CellGrid::kLower;
    bank.base = kLavaFloor;
    bank.high = kDepth;
    bank.lean = bank.other = LavaPit::kBank;
    bank.first = bank.last = {WallCourses::End::kInner};
    bank.own = &bank_style();
    bank.burnt = true;
    WallCourses::Run room;  // all of it, for what lies anywhere
    room.part = WallPart::kLower;
    room.storey = CellGrid::kLower;
    room.own = &bank_style();
    const auto set = [&](WallCourses::Way way, double line, double begins, double ends) { bank.way = way, bank.line = line, bank.from = begins - kUnder, bank.to = ends + kUnder; };
    // For an eye that goes around only one side of each face is drawn.
    const auto add_hollows = [&](double begins, double ends) {
        const size_t begun = corners.size();
        courses.add_hollows(bank, begins, ends, corners);
        for (size_t quad = begun; AllAround::is_on() && WallCourses::is_turned(bank.way) && quad + 4 <= corners.size(); quad += 4) std::swap(corners[quad + 1], corners[quad + 3]);
    };
    const auto is_here = [&](double y) { return y >= from && y < to; };
    for (const LavaPit& pit : grid.pits) {
        // What one sees between the boulders
        const double top = pit.top - LavaPit::kBank, bottom = pit.bottom + LavaPit::kBank;
        if (is_here(top)) {
            set(WallCourses::kSouth, pit.top, pit.left, pit.right);
            add_hollows(pit.left - kAll, pit.right + kAll);
        }
        for (const bool west : {true, false}) {
            if (from >= bottom || to <= top) break;
            set(west ? WallCourses::kEast : WallCourses::kWest, west ? pit.left : pit.right, pit.top, pit.bottom);
            add_hollows(from <= top ? top - kAll : from, to >= bottom ? bottom + kAll : to);
        }
        if (is_here(pit.bottom)) {
            set(WallCourses::kNorth, pit.bottom, pit.left, pit.right);
            add_hollows(pit.left - kAll, pit.right + kAll);
        }
        std::vector<WallCourses::Boulder> boulders;
        const Scattered all(pit);
        for (const Rock& rock : all.rocks()) {
            const WallCourses::Boulder boulder = lie(pit, rock);
            if (is_here(std::min(rock.y + boulder.deep, bottom - 0.01))) boulders.push_back(boulder);
        }
        const auto near = [&](const WallCourses::Boulder& boulder) { return -boulder.back * kToViewer[0] + (boulder.low + boulder.high) * kToViewer[1]; };
        std::sort(boulders.begin(), boulders.end(), [&](const WallCourses::Boulder& a, const WallCourses::Boulder& b) { return near(a) < near(b); });
        for (const WallCourses::Boulder& boulder : boulders) courses.add_boulder(room, boulder, corners);
    }
}

}  // namespace beyond
