#include "view/props.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/cells.h"
#include "view/houses.h"
#include "view/pieces.h"
#include "view/prop_builder.h"
#include "view/rampart_stones.h"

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
    if (kind == kShades && !has_shades()) return {};
    const int start = row_of(from), stop = std::max(row_of(to), start);
    const uint32_t* const first = first_of(group, kind);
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

double Props::Roof::size() const { return std::min({1.0, (front - back - 8) / (kBack + slope_front), (right - left - 12) / (2 * slope_aside)}); }

double Props::Roof::arch() const {
    const Place first = corner(false, false, 1), last = corner(true, true, 1);
    return std::clamp(std::min(last.x - first.x, last.y - first.y) * 0.07, 1.0, 4.6);
}

// The slopes are a little hollow, so they are steeper further up.
double Props::Roof::rise_after(double part) {
    constexpr double kHollow = 1.1;
    part = std::clamp(part, 0.0, 1.0);
    return kLow + (kHigh - kLow) * part - 4 * kHollow * part * (1 - part);
}

Props::Roof::Place Props::Roof::corner(bool is_right, bool is_front, double part) const {
    const double much = size(), aside = (kFoot + (slope_aside - kFoot) * part) * much, deep = (kFoot + ((is_front ? slope_front : kBack) - kFoot) * part) * much;
    return {is_right ? right - aside : left + aside, is_front ? front - deep : back + deep, rise_after(part)};
}

double Props::Roof::rise(double at_x, double at_y) const {
    if (at_x < left || at_x > right || at_y < back || at_y > front) return -1;
    if (boards) return (front - at_y) / (front - back) * kBoardsHigh;
    const auto part = [&](double in, double till) { return (in / size() - kFoot) / (till - kFoot); };
    const double high = rise_after(std::min({part(std::min(at_x - left, right - at_x), slope_aside), part(at_y - back, kBack), part(front - at_y, slope_front)}));
    const Place first = corner(false, false, 1), last = corner(true, true, 1);
    const double across = (at_x - first.x) / (last.x - first.x) * 2 - 1, below = (at_y - first.y) / (last.y - first.y) * 2 - 1;
    return high + arch() * std::max(1 - across * across, 0.0) * std::max(1 - below * below, 0.0);
}

double Props::Roof::find_row(double at_x, double drawn_y) const {
    constexpr double kUp = 0.559 / 0.829;  // so far up the picture goes what is higher by a pixel
    // The southernmost one that shows there hides all others.
    const auto is_further = [&](double at_y) { return at_y - kUp * std::max(rise(at_x, at_y), 0.0) > drawn_y; };
    double south = drawn_y + kUp * (kHigh + arch()) + 1, north = south - 1;
    for (; north > drawn_y && is_further(north); north -= 1) south = north;
    for (int i = 0; i < 10; i++) {
        const double middle = (north + south) / 2;
        (is_further(middle) ? south : north) = middle;
    }
    return north;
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

double Props::wall_over(double at_x, double at_y, bool is_open) const {
    constexpr double kMerlon = RampartStones::kMerlon.height * kPropRise, kNone = -1e6;
    if (walled.empty() || at_x < x || at_y < y) return kNone;
    const int column = static_cast<int>((at_x - x) / kTile), row = static_cast<int>((at_y - y) / kTile);
    if (column >= width || row >= height) return kNone;
    const uint8_t there = walled[static_cast<size_t>(row * width + column)];
    if (there == kNoWall || (there == kMayOpen && is_open)) return kNone;
    double high = kRampartHigh;
    for (const Raised& one : raised) {
        if (one.round && std::hypot(at_x - one.x, at_y - one.y) < one.wide) high = std::max(high, one.high);
    }
    return high + kMerlon;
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
        if (piece->step && AllAround::is_on()) {
            // The game has whoever climbs it on its top at once, and from the south that looks right. An eye behind him sees the steps that he goes up.
            constexpr double kSteps = 9.4, kSooner = 1.25;  // rows of its drawing, and how much before their end he is up there
            const double part = std::clamp((at_y - y - top * kTile) / kSteps, 0.0, 1.0);
            spot.y = at_y + (spot.y - at_y) * part;
            spot.z = base + found.rise * std::min(part * kSooner, 1.0);
        }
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

bool Props::is_dark(double at_x, double at_y) const {
    constexpr int kDark = 86 * Sheet::kColumns + 15;
    const int column = static_cast<int>(std::floor((at_x - x) / kTile)), row = static_cast<int>(std::floor((at_y - y) / kTile));
    const int lower = cell(kLower, column, row).tile, upper = cell(kUpper, column, row).tile;
    return lower == kDark || lower == kDark + 1 || upper == kDark || upper == kDark + 1;
}

bool Props::is_below_roof(double at_x, double at_y) const {
    return cell(kOver, static_cast<int>(std::floor((at_x - x) / kTile)), static_cast<int>(std::floor((at_y - y) / kTile))).house;
}

bool Props::find_roof(double at_x, double at_y, Spot& spot) const {
    const double across = (at_x - x) / kTile, down = (at_y - y) / kTile;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    const Prop& prop = cell(kOver, column, row).prop;
    if (!prop.is_top()) return false;
    const double base = is_on_lower(kOver, column, foot_of(kOver, column, row)) ? kLowerFloor : 0, tall = cell(kOver, column, row).house ? House::tall() : 1;
    const double drawn = at_y + prop.rows * kTile;
    for (const Roof& roof : roofs) {
        const double there = roof.find_row(at_x, drawn), high = roof.rise(at_x, there);
        if (high < 0) continue;
        spot = {there, base + (height_of_top(cell(kOver, column, row), at_x, drawn) + high) * House::tall(), at_y, drawn, 0, false, false};
        return true;
    }
    double rise = 0;
    for (int i = 0; i < 4; i++) {
        const double part_across = i % 2 ? across - column : 1 - (across - column), part_down = i / 2 ? down - row : 1 - (down - row);
        rise += rise_of_roof(column + i % 2, row + i / 2) * part_across * part_down;
    }
    const double on = at_y + prop.rows * kTile;
    spot = {on, base + (height_of_top(cell(kOver, column, row), at_x, on) + rise) * tall, at_y, on, 0, false, false};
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
