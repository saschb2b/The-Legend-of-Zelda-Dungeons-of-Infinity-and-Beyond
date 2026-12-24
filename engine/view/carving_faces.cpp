#include "view/carving_faces.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

#include "view/solids.h"

namespace beyond {

namespace {

constexpr int kSmooth = 2;       // steps between two cells that still run into each other
constexpr double kCell = Carving::kCell;
constexpr double kEdge = 0.7;    // how much a surface bends down where it ends
// The drawings have dark lines around them. The side of an edge takes its colour from further inside: in its own cell, or in the next.
constexpr double kInside = 1.5, kFurtherInside = 2.5, kInset = 0.3;
constexpr double kOverlap = 0.15;  // so that nothing is seen between two of them
constexpr double kBehind = 1.5;  // the top of the wall lies over what is behind its edge

class CarvingFaces {
public:
    CarvingFaces(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot, double more_u, std::vector<Corner>& to)
        : carving_(carving), frame_(frame), spot_(spot), step_(Carving::kStep * spot.stretch), more_u_(more_u), to_(to) {}
    std::vector<uint32_t> add();

private:
    // One corner of a cell: how far it is out of the wall, which way it faces and how much light gets there.
    struct Point {
        double out = 0, along = 0, down = 0, light = 1;
        bool operator==(const Point& other) const {
            return out == other.out && along == other.along && down == other.down && light == other.light;
        }
    };
    using Cell = std::array<Point, 4>;  // upper left, upper right, lower left, lower right

    int height(int column, int row) const {
        const double along = (column + 0.5) * kCell + spot_.along, down = (row - carving_.cap) * kCell + spot_.down;
        const bool shown = column >= spot_.first && column <= spot_.last && row >= carving_.cap && frame_.is_wall(along, down) && frame_.is_wall(along, down + kCell);
        return shown ? carving_.height(column, row) : Carving::kNothing;
    }
    bool runs_into(int here, int there) const { return there >= 0 && std::abs(there - here) <= kSmooth; }
    Point point_of(int column, int row, int corner) const;
    Cell cell_of(int column, int row) const;
    int matter_of(int column, int row) const;
    bool is_level(const Cell& cell) const;
    Corner corner(double along, double down, double out, const WallFrame::Place& way, double light, int matter, double show_along,
                  double show_down) const;
    void add_top(int first, int last, int row, const Cell& cell);
    void add_cap(int column);
    void add_side(int column, int row, int across, int down, const Cell& cell);
    void add_cell(int column, int row, const Cell& cell, int last);

    const Carving& carving_;
    const WallFrame& frame_;
    const CarvingSpot& spot_;
    const double step_, more_u_;
    std::vector<Corner>& to_;
};

CarvingFaces::Point CarvingFaces::point_of(int column, int row, int corner) const {
    const int here = height(column, row), across = corner % 2 ? 1 : -1, down = corner / 2 ? 1 : -1;
    const int beside = height(column + across, row), over = height(column, row + down), slant = height(column + across, row + down);
    const bool has_beside = runs_into(here, beside), has_over = runs_into(here, over);
    const bool has_slant = runs_into(here, slant) && (has_beside || has_over);
    const int count = 1 + has_beside + has_over + has_slant;
    Point point;
    point.out = (here + (has_beside ? beside : 0) + (has_over ? over : 0) + (has_slant ? slant : 0)) * step_ / count;
    // The slope from this side of the corner to the other one, or where the surface ends.
    const auto slope = [&](bool joined, int near, bool other_joined, int far_near, int far, int towards) {
        if (!joined && !other_joined) return near < here ? kEdge * towards : 0.0;
        const double rise = ((joined ? near - here : 0) + (other_joined ? far - far_near : 0)) * step_ / kCell / (joined + other_joined);
        return -rise * towards;
    };
    point.along = slope(has_beside, beside, has_over && has_slant, over, slant, across);
    point.down = slope(has_over, over, has_beside && has_slant, beside, slant, down);
    // What rises beside it takes light away.
    double hidden = 0;
    for (const int other : {beside, over, slant}) {
        if (other > here + kSmooth) hidden += (other - here) * 0.045;
    }
    point.light = 1 - std::min(hidden, 0.55);
    return point;
}

CarvingFaces::Cell CarvingFaces::cell_of(int column, int row) const {
    return {point_of(column, row, 0), point_of(column, row, 1), point_of(column, row, 2), point_of(column, row, 3)};
}

int CarvingFaces::matter_of(int column, int row) const {
    return carving_.is_other(column, row) ? carving_.other | carving_.flags : static_cast<int>(carving_.own);
}

bool CarvingFaces::is_level(const Cell& cell) const {
    return cell[0].along == 0 && cell[0].down == 0 && cell[0] == cell[1] && cell[0] == cell[2] && cell[0] == cell[3];
}

Corner CarvingFaces::corner(double along, double down, double out, const WallFrame::Place& way, double light, int matter, double show_along,
                            double show_down) const {
    if (spot_.shaded > 0) light *= 1 - 0.55 * std::max(1 - down / spot_.shaded, 0.0);
    along += spot_.along;
    down += spot_.down - carving_.cap * kCell;
    const WallFrame::Place at = frame_.at(along, down, out + spot_.out);
    // Beside its own picture there may be another one.
    const auto inside = [](double place, double size) { return std::clamp(place, kInset, size - kInset); };
    const WallFrame::Shown shown = frame_.shown(inside(show_along + spot_.along, frame_.wide()), inside(show_down + spot_.down, frame_.tall()));
    const double open = (0.70 + 0.30 * frame_.up(down)) * light;
    return {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(way.x, way.y, 255 * open, matter),
            static_cast<float>(shown.u + more_u_), static_cast<float>(shown.v)};
}

// The surface of one cell, or of some beside each other.
void CarvingFaces::add_top(int first, int last, int row, const Cell& cell) {
    const int matter = matter_of(first, row);
    for (int i = 0; i < 4; i++) {
        const Point& point = cell[static_cast<size_t>(i)];
        const double along = (i % 2 ? last + 1 : first) * kCell, down = (row + i / 2) * kCell;
        const double over_along = i % 2 ? kOverlap : -kOverlap, over_down = i / 2 ? kOverlap : -kOverlap;
        to_.push_back(corner(along + over_along, down + over_down, point.out, frame_.way(point.along, point.down, 1), point.light, matter, along, down));
    }
}

// Its level top, from the edge of the wall to its own front.
void CarvingFaces::add_cap(int column) {
    const Cell cell = cell_of(column, carving_.cap);
    for (int i = 0; i < 4; i++) {
        const double along = (column + i % 2) * kCell, below = carving_.cap * kCell;
        to_.push_back(corner(along, below, i / 2 ? cell[static_cast<size_t>(i % 2)].out : -kBehind, frame_.way(0, -1, 0.15), 1, carving_.own, along, i / 2 * below));
    }
}

// Where the surface ends, down to the next one or to the wall.
void CarvingFaces::add_side(int column, int row, int across, int down, const Cell& cell) {
    const int here = height(column, row), beside = height(column + across, row + down);
    if (beside >= here || runs_into(here, beside) || (down < 0 && carving_.cap && row == carving_.cap)) return;
    constexpr double kUpper = 0.95, kLower = 0.62;
    const double wall = down < 0 ? -kBehind : -0.3;
    // The first of the two corners at this edge, and the way from each to the one of the neighbour at the same place
    const int first = across > 0 ? 1 : 0, next = across ? 2 : 1, over = across ? -across : 2;
    const Cell other = beside >= 0 ? cell_of(column + across, row + down) : Cell{};
    const WallFrame::Place way = frame_.way(across, down, 0.25);
    const int matter = matter_of(column, row);
    const double inside = runs_into(here, height(column - across, row - down)) ? kFurtherInside : kInside;
    for (int i = 0; i < 4; i++) {
        const int at = first + i % 2 * next;
        const bool foot = i / 2;
        const double along = (column + at % 2) * kCell, below = (row + at / 2) * kCell;
        const double out = !foot ? cell[static_cast<size_t>(at)].out : beside >= 0 ? other[static_cast<size_t>(at + over)].out : wall;
        to_.push_back(corner(along, below, out, way, foot ? kLower : kUpper, matter, along - across * inside, below - down * inside));
    }
}

void CarvingFaces::add_cell(int column, int row, const Cell& cell, int last) {
    const WallFrame::Side side = frame_.side();
    // Those that face down or away from the camera are never seen.
    for (int at = column; at <= last; at++) add_side(at, row, 0, -1, cell);
    if (side != WallFrame::kEast) add_side(column, row, -1, 0, cell);
    if (side != WallFrame::kWest) add_side(last, row, 1, 0, cell);
    add_top(column, last, row, cell);
}

std::vector<uint32_t> CarvingFaces::add() {
    std::vector<uint32_t> ends;
    const size_t before = to_.size();
    const bool turned = frame_.side() == WallFrame::kWest || frame_.side() == WallFrame::kEast;
    // From the foot of the wall to its top, and on the walls at the sides from the north to the south.
    for (int row = carving_.rows - 1; row >= 0; row--) {
        for (int i = 0; i < carving_.columns; i++) {
            const int column = frame_.side() == WallFrame::kWest ? carving_.columns - 1 - i : i;
            if (height(column, row) < 0) continue;
            const Cell cell = cell_of(column, row);
            int last = column;
            if (!turned && is_level(cell)) {
                while (last + 1 < carving_.columns && height(last + 1, row) == height(column, row) && matter_of(last + 1, row) == matter_of(column, row) &&
                       cell_of(last + 1, row) == cell) last++;
            }
            add_cell(column, row, cell, last);
            i += last - column;
        }
        if (row > 0 && row == carving_.cap) {
            for (int column = 0; column < carving_.columns; column++) {
                if (height(column, row) >= 0) add_cap(column);
            }
        }
        ends.push_back(static_cast<uint32_t>((to_.size() - before) / 4));
    }
    return ends;
}

}  // namespace

std::vector<uint32_t> add_carving(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot, double more_u, std::vector<Corner>& to) {
    return CarvingFaces(carving, frame, spot, more_u, to).add();
}

void add_wall_shade(const WallShade& shade, const WallFrame& frame, std::vector<Corner>& to) {
    constexpr double kOut = 0.2;
    const double middle = (shade.top + shade.bottom) / 2, left = std::max(shade.left, frame.first(middle)), right = std::min(shade.right, frame.last(middle));
    if (right <= left) return;
    for (int i = 0; i < 4; i++) {
        const WallFrame::Place at = frame.at(i % 2 ? right : left, i / 2 ? shade.bottom : shade.top, kOut);
        to.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z),
                      body_colour(i % 2 ? 1 : -1, i / 2 ? 1 : -1, 255 * shade.dark, Matter::kShade), 0, 0});
    }
}

}  // namespace beyond
