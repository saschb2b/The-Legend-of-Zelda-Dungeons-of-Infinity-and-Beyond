#include "view/rampart.h"

#include <algorithm>
#include <cmath>

#include "view/atlas.h"
#include "view/cells.h"
#include "view/chance.h"

namespace beyond {

namespace {

using Stones = RampartStones;

static_assert(Stones::kHeight <= WallStones::kHeight, "they lie in the same strip of the canvas");

constexpr double kPi = 3.14159265358979323846;
constexpr int kFaceTop = Stones::kDeep + Stones::kCoping;
constexpr double kFace = -2, kEdge = -0.5;     // how far the face and the coping stand out over the line of the foot
constexpr double kPiece = 16;                  // no face is longer, because the lighter qualities only know the light at its corners
constexpr double kPast = 32;                   // so far it goes on past the sides of the room
constexpr double kBetween = 20, kFirst = 8;    // from the middle of one merlon to the next, and that of one of them in the room
constexpr int kButtressEvery = 6;              // merlons
constexpr double kDeepMerlon = Stones::kDeep;
constexpr double kTowerWide = 17.5, kTowerIn = 15;  // its radius at the foot, and how far its middle is from both lines of the corner

int pieces_of(double length) { return std::max(static_cast<int>(std::ceil(length / kPiece)), 1); }

}  // namespace

Rampart::Rampart(PropBuilder& builder, Props& props, bool runs)
    : builder_(builder), props_(props), runs_(runs), solid_(static_cast<size_t>(props.width * props.height)) {
    // A top lies further north in the game's picture than in the room. The upper rows of a side show the front beside it.
    const auto fill = [&](int column, int row) {
        if (row < props_.height) solid_[static_cast<size_t>(row * props_.width + column)] = 1;
    };
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int column = 0; column < props.width; column++) {
            int slope = 0;
            for (int row = 0; row < props.height; row++) {
                const PropCell& cell = props.cell(plane, column, row);
                if (!cell.rampart) continue;
                if (cell.prop.is_top()) fill(column, row + cell.prop.rows);
                if (cell.prop.shape == Prop::kSlope && slope++ >= cell.prop.rows) fill(column, row);
            }
        }
    }
    souths_ = runs_of(false);
    easts_ = runs_of(true);
    row_ = props.height;
    for (const Run& run : souths_) row_ = std::min(row_, run.line - 1);
}

bool Rampart::is_there(const Props& props) {
    return std::any_of(props.cells.begin(), props.cells.end(), [](const PropCell& cell) { return cell.rampart; });
}

bool Rampart::is_wall(int column, int row) const {
    return column >= 0 && row >= 0 && column < props_.width && row < props_.height && solid_[static_cast<size_t>(row * props_.width + column)];
}

// What faces the north is never seen, and nothing that faces the west stands east of the middle.
std::vector<Rampart::Run> Rampart::runs_of(bool east) const {
    std::vector<Run> runs;
    const int lines = east ? props_.width : props_.height, length = east ? props_.height : props_.width;
    const auto is = [&](int line, int at) { return east ? is_wall(line, at) : is_wall(at, line); };
    for (int line = 1; line < lines; line++) {
        for (int at = 0; at < length; at++) {
            if (!is(line - 1, at) || is(line, at)) continue;
            Run run;
            run.line = line;
            run.first = at;
            while (at < length && is(line - 1, at) && !is(line, at)) at++;
            run.end = at;
            run.closed_first = is(line, run.first - 1);
            run.closed_end = is(line, run.end);
            run.open_first = !east && run.first == 0;
            run.open_end = !east && run.end == length;
            runs.push_back(run);
        }
    }
    return runs;
}

double Rampart::height_of(int courses) { return (Stones::kCoping + courses * Stones::kCourse + 1 + Stones::kPlinth) * kPropRise; }

// In the order in which one hides the next. It is darker below the coping and close to the ground.
std::vector<Rampart::Strip> Rampart::strips_of(int courses) {
    const int slope = kFaceTop + courses * Stones::kCourse, plinth = slope + Stones::kSlope;
    const auto high = [&](int row) { return height_of(courses) - (row - Stones::kDeep) * kPropRise; };
    const auto rib = [&](double out, int row, double light) { return Rib{out, high(row), row, light}; };
    const Rib edge{0, Stones::kPlinth * kPropRise, plinth, 0.95}, foot{0, 0, plinth + Stones::kPlinth, 0.5};
    return {
        {rib(kFace, kFaceTop, 0.45), rib(kFace, kFaceTop + 5, 0.95), 0},
        {rib(kFace, kFaceTop + 5, 0.95), rib(kFace, slope, 0.85), 0},
        {rib(kFace, slope, 0.75), edge, 0.6},
        {edge, foot, 0},
        {rib(kEdge, Stones::kDeep, 1), rib(kEdge, kFaceTop, 0.9), 0},
        {{kEdge - Stones::kDeep, high(Stones::kDeep), 0, 1}, rib(kEdge, Stones::kDeep, 1), 1},
    };
}

// --- Faces -----------------------------------------------------------------------------------------------------------

void Rampart::add(const Area& part, const Point (&at)[4], double across, double down, double up, int flags) {
    const double level = std::sqrt(1 - up * up);
    const PropBuilder::Look look{across * level, down * level, 1, Matter::kWet | flags};
    const double u = static_cast<double>(Props::kOnCanvas) + Atlas::kRampart + part.x, v = Atlas::kRoofsTop + part.y;
    Corner corners[4];
    for (int i = 0; i < 4; i++) {
        const Point& point = at[i];
        corners[i] = PropBuilder::corner(point.x, point.y, point.z, look, point.light, u + point.column, v + point.row);
    }
    builder_.add({Props::kOnUpper, row_, PropBuilder::kBodyTurn, static_cast<double>(count_++), 0, foot_}, corners);
}

// `find(i, out)` says where the wall is after so many pieces.
template <typename Find>
void Rampart::add_strips(const Area& part, const std::vector<Strip>& strips, int pieces, Find&& find) {
    for (const Strip& strip : strips) {
        for (int i = 0; i < pieces; i++) {
            Point points[4];
            double across = 0, down = 0;
            for (int corner = 0; corner < 4; corner++) {
                const Rib& rib = corner < 2 ? strip.from : strip.to;
                const Place place = find(i + corner % 2, rib.out);
                points[corner] = {place.x, place.y, rib.high, place.column, static_cast<double>(rib.row), rib.light};
                across += place.across / 4;
                down += place.down / 4;
            }
            if (is_seen(points[0].x, across, down, strip.up)) add(part, points, across, down, strip.up);
        }
    }
}

// Whether a side is turned to the eye, which looks down from the south above the middle of the room.
bool Rampart::is_seen(double x, double across, double down, double up) const {
    constexpr double kAside = 0.0032, kSouth = 0.67;
    return across * (props_.x + props_.width * kTile / 2.0 - x) * kAside + down * kSouth + up > 0.02;
}

// The soft shade beside something that stands out from a wall.
void Rampart::add_dark(double x0, double x1, double y, double low, double high, double dark) {
    Corner corners[4];
    for (int i = 0; i < 4; i++) {
        const PropBuilder::Look look{i % 2 ? 1.0 : -1.0, i / 2 ? 1.0 : -1.0, 1, Matter::kShade};
        corners[i] = PropBuilder::corner(i % 2 ? x1 : x0, y, i / 2 ? low : high, look, dark, 0, 0);
    }
    builder_.add({Props::kOnUpper, row_, PropBuilder::kBodyTurn, static_cast<double>(count_++), 0, foot_}, corners);
}

// --- Walls -----------------------------------------------------------------------------------------------------------

// Where something is that stands out so far. At a corner both walls meet there.
double Rampart::along(const Run& run, double at, double out) {
    if (at <= run.first) return run.first * kTile + (run.open_first ? -kPast : run.closed_first ? out : -out);
    if (at >= run.end) return run.end * kTile + (run.open_end ? kPast : run.closed_end ? -out : out);
    return at * kTile;
}

void Rampart::add_wall(const Run& run, bool east) {
    const double line = run.line * kTile;
    const int pieces = pieces_of((run.end - run.first) * kTile);
    add_strips(east ? Stones::kSide : Stones::kFront, strips_of(Stones::kWall), pieces, [&](int i, double out) {
        const double at = along(run, run.first + static_cast<double>(i) * (run.end - run.first) / pieces, out);
        if (east) return Place{props_.x + line + out, props_.y + at, 1, 0, at - run.first * kTile + Stones::kMargin};
        return Place{props_.x + at, props_.y + line + out, 0, 1, at + kPast};
    });
}

// Where the guards walk.
void Rampart::add_way() {
    const double z = height_of(Stones::kWall);
    for (int row = 0; row < props_.height; row++) {
        for (int column = 0; column < props_.width; column++) {
            if (!is_wall(column, row)) continue;
            const int first = column;
            while (is_wall(column + 1, row) && (column + 1) % 2) column++;
            const double left = first ? first * kTile : -kPast, right = column + 1 < props_.width ? (column + 1) * kTile : column * kTile + kPast;
            const double u = std::fmod(first * kTile, Stones::kWalk.width), v = std::fmod(row * kTile, Stones::kWalk.height), wide = right - left;
            const double x = props_.x + left, y = props_.y + row * kTile;
            add(Stones::kWalk, {{x, y, z, u, v, 1}, {x + wide, y, z, u + std::min(wide, 16.0), v, 1}, {x, y + kTile, z, u, v + kTile, 1},
                                {x + wide, y + kTile, z, u + std::min(wide, 16.0), v + kTile, 1}}, 0, 0, 1);
        }
    }
}

// Every sixth merlon has one below it. They end at the coping with a slope.
void Rampart::add_buttresses(const Run& run) {
    constexpr double kOut = 1.2, kHalf = Stones::kButtress.width / 2.0;
    const int rows = Stones::kButtress.height, cap = Stones::kButtressCap;
    const std::vector<Strip> strips = {
        {{kFace, rows * kPropRise, 0, 1}, {kOut, (rows - cap) * kPropRise, cap, 1}, 0.6},
        {{kOut, (rows - cap) * kPropRise, cap, 0.95}, {kOut, 0, rows, 0.55}, 0},
    };
    for (int number = -1; number * kBetween < props_.width * kTile; number++) {
        const double middle = kFirst + number * kBetween;
        if (number % kButtressEvery != kButtressEvery - 1 || middle - kHalf < run.first * kTile + 2 || middle + kHalf > run.end * kTile - 2) continue;
        add_dark(props_.x + middle - kHalf - 5, props_.x + middle + kHalf + 5, props_.y + run.line * kTile, -8, (rows + 4) * kPropRise, 0.45);
        add_strips(Stones::kButtress, strips, 1, [&](int i, double out) {
            return Place{props_.x + middle + (i * 2 - 1) * kHalf, props_.y + run.line * kTile + out, 0, 1, i * kHalf * 2};
        });
    }
}

// Merlons stand on the coping. None of them is cut off by a corner.
void Rampart::add_merlons(const Run& run) {
    const double z = height_of(Stones::kWall), wide = Stones::kMerlon.width;
    const double first = run.open_first ? -kPast : run.first * kTile + (run.closed_first ? 4 : kTowerIn + kTowerWide + 2);
    const double end = run.open_end ? props_.width * kTile + kPast : run.end * kTile - (run.closed_end ? 4 : kTowerIn + kTowerWide + 2);
    for (double middle = kFirst - kBetween * 2; middle < end; middle += kBetween) {
        if (middle - wide / 2 >= first && middle + wide / 2 <= end) add_merlon(props_.x + middle, props_.y + run.line * kTile + kEdge, z, 0, 1, wide, kDeepMerlon);
    }
}

// The middle of its outer edge, and the way that looks.
void Rampart::add_merlon(double x, double y, double z, double across, double down, double wide, double deep) {
    const int kind = static_cast<int>(chance(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), 151) * Stones::kMerlons);
    Area front = Stones::kMerlon, top = Stones::kMerlonTop;
    front.x += kind * Stones::kNextMerlon;
    top.x += kind * Stones::kNextMerlon;
    const double high = z + front.height * kPropRise, right_x = down, right_y = -across;
    const auto point = [&](double aside, double in, double height, double column, double row, double light) {
        return Point{x + right_x * aside - across * in, y + right_y * aside - down * in, height, column, row, light};
    };
    const double half = wide / 2, rows = front.height;
    if (down == 1) props_.raised.push_back({x, y - deep / 2, half, deep / 2, high, false});
    const double from = (front.width - wide) / 2, to = from + wide;
    const auto face = [&](double aside0, double in0, double aside1, double in1, double u0, double u1, double way_x, double way_y) {
        if (!is_seen(x, way_x, way_y)) return;
        add(front, {point(aside0, in0, high, u0, 0, 1), point(aside1, in1, high, u1, 0, 1), point(aside0, in0, z, u0, rows, 0.72),
                    point(aside1, in1, z, u1, rows, 0.72)}, way_x, way_y, 0);
    };
    face(half, deep, -half, deep, from, to, -across, -down);
    face(-half, deep, -half, 0, 0, deep, -right_x, -right_y);
    face(half, 0, half, deep, 0, deep, right_x, right_y);
    face(-half, 0, half, 0, from, to, across, down);
    add(top, {point(-half, deep, high, from, 0, 1), point(half, deep, high, to, 0, 1), point(-half, 0, high, from, top.height, 1),
              point(half, 0, high, to, top.height, 1)}, 0, 0, 1);
}

// --- The tower -------------------------------------------------------------------------------------------------------

void Rampart::add_tower(double x, double y) {
    constexpr int kPieces = 16, kMerlons = 8;
    constexpr double kAround = 100, kWideMerlon = 8.4, kDeep = 4.6;  // degrees to both sides of the south that can be seen
    const std::vector<Strip> strips = strips_of(Stones::kTall);
    const auto around = [&](double turn, double out, double column) {
        const double across = std::sin(turn), down = std::cos(turn), far = kTowerWide + out;
        return Place{x + across * far, y + down * far, across, down, column};
    };
    const double half = Stones::kTower.width;
    add_dark(x - kTowerWide - 7, x, y + kTowerIn, -10, height_of(Stones::kWall) + 6, 0.55);
    add_strips(Stones::kTower, {strips.begin(), strips.end() - 1}, kPieces, [&](int i, double out) {
        const double turn = (2.0 * i / kPieces - 1) * kAround * kPi / 180;
        return around(turn, out, (turn / kPi + 0.5) * half);
    });
    const double z = height_of(Stones::kTall), wide = Stones::kFloor.width / 2.0 - 5;
    add(Stones::kFloor, {{x - wide, y - wide, z, 5, 5, 0.9}, {x + wide, y - wide, z, 5 + 2 * wide, 5, 0.9}, {x - wide, y + wide, z, 5, 5 + 2 * wide, 0.8},
                         {x + wide, y + wide, z, 5 + 2 * wide, 5 + 2 * wide, 0.8}}, 0, 0, 1);
    for (const double from : {0.0, kPi}) {
        add_strips(Stones::kTower, {strips.end() - 1, strips.end()}, kPieces / 2, [&](int i, double out) {
            return around(from + 2 * kPi * i / kPieces, out, half * 2 * i / kPieces);
        });
    }
    // From the north to the south, because each may hide a part of the next.
    std::vector<double> turns;
    for (int i = 0; i < kMerlons; i++) turns.push_back(2 * kPi * (i + 0.5) / kMerlons);
    std::sort(turns.begin(), turns.end(), [](double a, double b) { return std::cos(a) < std::cos(b); });
    for (const double turn : turns) {
        const Place place = around(turn, kEdge - 0.6, 0);
        add_merlon(place.x, place.y, z, place.across, place.down, kWideMerlon, kDeep);
    }
    builder_.add_foot(row_, x + 1, y + 2, 0, kTowerWide + 6, kTowerWide + 5, 210, true);
    props_.raised.push_back({x, y, kTowerWide, kTowerWide, z, true});
}

// --- What water does -------------------------------------------------------------------------------------------------

// Threads of water, as two quads on every piece of their way. Their corners say how far they are from its middle, from -1 to 1, and how
// long it is already.
void Rampart::add_threads(const Run& run) {
    constexpr double kWide = 0.85;
    constexpr int kEach = 96;
    const std::vector<Strip> strips = strips_of(Stones::kWall);
    const double first = run.open_first ? -kPast : run.first * kTile + 6, end = run.open_end ? props_.width * kTile + kPast : run.end * kTile - 6;
    int number = 0;
    for (const Stones::Thread& thread : Stones::threads()) {
        double length = ++number * kEach;
        if (thread.front().across - kPast < first || thread.front().across - kPast > end) continue;
        const auto put = [&](double x0, double x1, double y0, double y1, double z0, double z1, double u, double v0, double v1, bool falls) {
            const Area nowhere{-Atlas::kRampart, -Atlas::kRoofsTop, 0, 0};
            const double left = falls ? -u : v0, right = falls ? u : v1;
            const auto point = [&](double x, double y, double z, double a, double b) { return Point{props_.x + x, props_.y + y, z, a, b, 1}; };
            if (falls) add(nowhere, {point(x0 - kWide, y0, z0, left, v0), point(x0 + kWide, y0, z0, right, v0), point(x1 - kWide, y1, z1, left, v1),
                                     point(x1 + kWide, y1, z1, right, v1)}, 0, 1, 0, kFlames);
            else add(nowhere, {point(x0, y0, z0 + kWide * kPropRise, -u, v0), point(x1, y1, z1 + kWide * kPropRise, -u, v1),
                               point(x0, y0, z0 - kWide * kPropRise, u, v0), point(x1, y1, z1 - kWide * kPropRise, u, v1)}, 0, 1, 0, kFlames);
        };
        const double line = run.line * kTile;
        for (size_t i = 0; i + 1 < thread.size(); i++) {
            const Stones::Place &from = thread[i], &to = thread[i + 1];
            if (from.row == to.row) {
                const double high = (Stones::kFront.height - from.row - 0.5) * kPropRise, aside = std::abs(to.across - from.across);
                put(from.across + 0.5 - kPast, to.across + 0.5 - kPast, line + kFace, line + kFace, high, high, 1, length, length + aside, false);
                length += aside;
                continue;
            }
            for (const Strip& strip : strips) {
                if (strip.up == 1 || strip.from.out == kEdge) continue;
                const double above = std::max(from.row + 0.5, static_cast<double>(strip.from.row)), below = std::min(to.row + 0.5, static_cast<double>(strip.to.row));
                if (below <= above) continue;
                const auto part_of = [&](double row) { return (row - strip.from.row) / (strip.to.row - strip.from.row); };
                const auto out_at = [&](double row) { return line + strip.from.out + (strip.to.out - strip.from.out) * part_of(row); };
                const auto high_at = [&](double row) { return strip.from.high + (strip.to.high - strip.from.high) * part_of(row); };
                const double x = from.across + 0.5 - kPast;
                put(x, x, out_at(above), out_at(below), high_at(above), high_at(below), 1, length, length + below - above, true);
                length += below - above;
            }
        }
    }
}

void Rampart::add_shade(const Run& run, bool east) {
    constexpr double kEvery = 16, kHalf = 20, kDeep = 5;
    const double first = run.open_first ? -kPast : run.first * kTile, end = run.open_end ? props_.width * kTile + kPast : run.end * kTile;
    for (double at = first + kEvery / 2; at < end; at += kEvery) {
        const double line = run.line * kTile + 1;
        if (east) builder_.add_foot(row_, props_.x + line, props_.y + at, 0, kDeep, kHalf, 190, false);
        else builder_.add_foot(row_, props_.x + at, props_.y + line, 0, kHalf, kDeep, 190, false);
    }
}

// --- All of it -------------------------------------------------------------------------------------------------------

// From the back to the front. What is further south comes later, and the tower stands before both of its walls.
void Rampart::build() {
    foot_ = row_;
    add_way();
    for (const Run& run : souths_) {
        foot_ = run.line;
        for (const Run& side : easts_) {
            if (side.end != run.line) continue;
            add_wall(side, true);
            add_shade(side, true);
        }
        add_wall(run, false);
        add_buttresses(run);
        if (runs_) add_threads(run);
        add_merlons(run);
        add_shade(run, false);
        if (!run.open_end && !run.closed_end) add_tower(props_.x + run.end * kTile - kTowerIn, props_.y + run.line * kTile - kTowerIn);
    }
}

}  // namespace beyond
