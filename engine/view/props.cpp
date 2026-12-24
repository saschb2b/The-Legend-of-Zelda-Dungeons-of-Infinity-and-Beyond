#include "view/props.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/cells.h"
#include "view/pieces.h"
#include "view/prop_builder.h"

namespace beyond {

namespace {
constexpr PropCell kNothing = {};
constexpr double kRoofRise = 11;  // from a roof's edge to its ridge
}  // namespace

const PropCell& Props::cell(int plane, int column, int row) const {
    if (column < 0 || row < 0 || column >= width || row >= height) return kNothing;
    return cells[static_cast<size_t>((plane * height + row) * width + column)];
}

Props::Range Props::between(Group group, double from, double to, Kind kind) const {
    const auto row_of = [&](double at) { return static_cast<int>(std::clamp(std::ceil((at - y) / kRow), 0.0, static_cast<double>(rows))); };
    const int start = row_of(from), stop = std::max(row_of(to), start);
    const uint32_t* first = starts.data() + (int{kind} * kGroups + group) * rows;
    return {first[start], first[stop] - first[start]};
}

Props::Stretch Props::rows_of_top(int plane, int column, int row) const {
    const int high = cell(plane, column, row).prop.rows;
    const auto goes_on = [&](int at) {
        const Prop& prop = cell(plane, column, at).prop;
        return prop.is_top() && prop.rows == high;
    };
    Stretch found{row, row};
    while (goes_on(found.first - 1)) found.first--;
    while (goes_on(found.last + 1)) found.last++;
    return found;
}

int Props::foot_of(int plane, int column, int row) const {
    const Prop* prop = &cell(plane, column, row).prop;
    if (prop->is_top()) return row + 1 + prop->rows;
    while (prop->rows == 0 && cell(plane, column, row + 1).prop.shape == Prop::kFront) prop = &cell(plane, column, ++row).prop;
    return row + (prop->rows ? prop->rows : 1);
}

bool Props::is_on_lower(int plane, int column, int foot) const {
    if (plane != kOver) return plane == kLower;
    return !cell(kLower, column, std::min(foot, height) - 1).cover;
}

// Tiles from a corner to the edge of its roof, going one way.
int Props::tiles_to_edge(int column, int row, int across, int down) const {
    for (int steps = 0;; steps++, column += across, row += down) {
        for (int i = 0; i < 4; i++) {
            if (cell(kOver, column - i % 2, row - i / 2).prop.shape != Prop::kRoof) return steps;
        }
    }
}

double Props::Roof::rise(double at_x, double at_y) const {
    const double in = std::min(at_y - back, front - at_y);
    return (gable ? (at_x < left || at_x > right ? -1.0 : in) : std::min({in, at_x - left, right - at_x})) * kRoofPitch;
}

// Those of houses are known. All others climb from all sides, slowest from the front where their pictures show the slope.
double Props::rise_of_roof(int column, int row) const {
    constexpr int kFront = 2;  // rows of tiles, by which its picture is higher up
    double high = -1;
    for (const Roof& roof : roofs) high = std::max(high, roof.rise(x + column * kTile, y + (row + kFront) * kTile));
    if (high >= 0) return high;
    const double left = tiles_to_edge(column, row, -1, 0) / 2.0, right = tiles_to_edge(column, row, 1, 0) / 2.0;
    const double back = tiles_to_edge(column, row, 0, -1), front = tiles_to_edge(column, row, 0, 1) / 3.0;
    return std::min({left, right, back, front, 1.0}) * kRoofRise;
}

// The whole piece that shows this tile, its upper left tile, and whether it stands as in a mirror. What lies below one of its tiles over the
// player is behind it and hidden, as in the flat picture.
const Piece* Props::piece_at(int plane, int column, int row, int& left, int& top, bool& mirrored) const {
    const auto look = [&](int beside) -> const Piece* {
        const PropCell& here = cell(plane, beside, row);
        if (!here.whole || !here.prop.piece) return nullptr;  // stakes and bridges are built in another way
        const Piece& piece = kPieceTable[here.prop.piece - 1];
        mirrored = here.prop.mirrored;
        left = beside - here.prop.at % piece.width;
        top = row - here.prop.at / piece.width;
        return column >= left && column < left + piece.width ? &piece : nullptr;
    };
    if (const Piece* const own = look(column)) return own;
    // A plate may have the place of some tiles of its table. Those beside it know that they belong together.
    constexpr int kWidest = 3;
    for (int far = 1; cell(plane, column, row).upon && far <= kWidest; far++) {
        for (const int beside : {column - far, column + far}) {
            if (const Piece* const around = look(beside)) return around;
        }
    }
    return nullptr;
}

void Props::raise(const Raised& body) {
    const Raised before = raised.empty() ? body : hull;
    const auto join = [](double at, double size, double other_at, double other_size, double& middle, double& half) {
        const double from = std::min(at - size, other_at - other_size), to = std::max(at + size, other_at + other_size);
        middle = (from + to) / 2;
        half = (to - from) / 2;
    };
    join(before.x, before.wide, body.x, body.wide, hull.x, hull.wide);
    join(before.y, before.deep, body.y, body.deep, hull.y, hull.deep);
    hull.high = std::max(before.high, body.high);
    raised.push_back(body);
}

// Of a top over the floor that carries it, at a place on that floor.
double Props::height_of_top(const PropCell& cell, double at_x, double at_y) const {
    if (!cell.rampart) return cell.prop.rows * kTile * kPropRise;
    double high = kRampartHigh;
    for (const Raised& one : raised) {
        const double across = (at_x - one.x) / one.wide, down = (at_y - one.y) / one.deep;
        if (one.round ? across * across + down * down < 1 : std::fabs(across) < 1 && std::fabs(down) < 1) high = std::max(high, one.high);
    }
    return high;
}

bool Props::find_spot(double at_x, double at_y, bool lower, Spot& spot) const {
    if (at_x < x || at_y < y) return false;
    const int column = static_cast<int>((at_x - x) / kTile), row = static_cast<int>((at_y - y) / kTile);
    if (column >= width || row >= height) return false;
    int plane = lower ? kLower : kUpper, left = 0, top = 0;
    bool mirrored = false;
    if (!lower && cell(plane, column, row).prop.shape == Prop::kFlat && !cell(plane, column, row).cover) plane = kLower;
    const double base = plane == kLower ? kLowerFloor : 0;
    if (const Piece* const piece = piece_at(plane, column, row, left, top, mirrored)) {
        const int tall = piece->height * kTile;
        const double end = y + top * kTile + tall;
        const double across = at_x - x - left * kTile;
        const SolidSpot found = find_solid(piece->parts, piece->count_parts(), tall, mirrored ? piece->width * kTile - across : across, at_y - y - top * kTile);
        if (found.kind == SolidSpot::kNothing) return false;
        spot = {end - found.north, base + found.rise, found.kind == SolidSpot::kCard ? end : at_y, end, 0, piece->step, false};
        return true;
    }
    const Prop& prop = cell(plane, column, row).prop;
    if (prop.is_top()) {
        const Stretch rows_there = rows_of_top(plane, column, row);
        const double on = at_y + prop.rows * kTile;
        spot = {on, base + height_of_top(cell(plane, column, row), at_x, on), at_y, y + (rows_there.last + 1 + prop.rows) * kTile, 0, false, false};
        return true;
    }
    if (prop.shape == Prop::kLog) {
        constexpr double kSunk = 0.6;  // between two of them
        spot = {at_y, kLogHigh - kSunk, at_y, at_y, 0, true, false};
        return !lower;
    }
    if (!prop.stands() && prop.shape != Prop::kFront) return false;
    const double end = y + foot_of(plane, column, row) * kTile - prop.gap;
    spot = {end, base, end, end, 0, false, prop.shape == Prop::kFront};
    return true;
}

bool Props::has_shape(ThingShape shape, double left, double foot, bool lower) const {
    const double across = (left - x) / kTile, down = (foot - y) / kTile;
    const int column = static_cast<int>(across), row = static_cast<int>(down) - 1;
    if (shape == ThingShape::kNone || across != column || down != row + 1) return false;
    int first = 0, top = 0;
    bool mirrored = false;
    const Piece* const piece = piece_at(lower ? kLower : kUpper, column, row, first, top, mirrored);
    return piece && piece->shape == shape && first == column && top + piece->height == row + 1;
}

bool Props::find_roof(double at_x, double at_y, Spot& spot) const {
    const double across = (at_x - x) / kTile, down = (at_y - y) / kTile;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    const Prop& prop = cell(kOver, column, row).prop;
    if (!prop.is_top()) return false;
    const double base = is_on_lower(kOver, column, foot_of(kOver, column, row)) ? kLowerFloor : 0;
    double rise = 0;
    for (int i = 0; i < 4; i++) {
        const double part_across = i % 2 ? across - column : 1 - (across - column), part_down = i / 2 ? down - row : 1 - (down - row);
        rise += rise_of_roof(column + i % 2, row + i / 2) * part_across * part_down;
    }
    const double on = at_y + prop.rows * kTile;
    spot = {on, base + height_of_top(cell(kOver, column, row), at_x, on) + rise, at_y, on, 0, false, false};
    return true;
}

bool Props::blocks(double at_x, double at_y, double high, bool lower) const {
    const int column = static_cast<int>(std::floor((at_x - x) / kTile)), here = static_cast<int>(std::floor((at_y - y) / kTile));
    if (column < 0 || column >= width) return false;
    for (const int plane : {lower ? kLower : kUpper, kOver}) {
        // What stands, and has its foot here
        constexpr double kClose = 5;
        const int row = static_cast<int>(std::floor((at_y - high / kPropRise - y) / kTile));
        if (row >= 0 && row < height && cell(plane, column, row).prop.stands()) {
            const int foot = foot_of(plane, column, row);
            if (is_on_lower(plane, column, foot) == lower && std::fabs(y + foot * kTile - at_y) < kClose) return true;
        }
        // The top of a house, which is drawn higher up the taller its front is
        constexpr int kTallest = 6;
        for (int rows_up = 1; rows_up <= kTallest; rows_up++) {
            const Prop& top = cell(plane, column, here - rows_up).prop;
            if (top.is_top() && top.rows == rows_up && is_on_lower(plane, column, here + 1) == lower && high < rows_up * kTile * kPropRise) return true;
        }
    }
    return false;
}

Props build_props(std::vector<PropCell> cells, int width, int height, double x, double y, bool leaves) {
    Props props;
    props.width = width;
    props.height = height;
    props.x = x;
    props.y = y;
    props.cells = std::move(cells);
    PropBuilder builder(props, leaves);
    while (builder.step()) {}
    builder.finish();
    return props;
}

}  // namespace beyond
