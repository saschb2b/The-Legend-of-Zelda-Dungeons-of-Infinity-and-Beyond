#include "view/rampart.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/atlas.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/valley.h"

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
    : builder_(builder), props_(props), runs_(runs), solid_(static_cast<size_t>(props.width * props.height)), eye_(props.x + props.width * kTile / 2.0) {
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
    find_runs();
}

Rampart::Rampart(PropBuilder& builder, Props& frame, const Annex& annex, int top, double eye)
    : builder_(builder), props_(frame), runs_(false), solid_(static_cast<size_t>(frame.width * frame.height)), z_(annex.z), mirror_(annex.mirror), is_annex_(true), has_tower_(annex.has_tower), eye_(eye) {
    const int line = static_cast<int>((annex.line - frame.y) / kTile);
    for (int row = top; row < line; row++) std::fill_n(solid_.begin() + row * frame.width + annex.first, annex.end - annex.first, 1);
    find_runs();
}

void Rampart::find_runs() {
    souths_ = runs_of(false);
    easts_ = runs_of(true);
    row_ = props_.height;
    for (const Run& run : souths_) row_ = std::min(row_, run.line - 1);
}

// It belongs to a row of the room, so it counts them as the room does.
void Rampart::add_annex(PropBuilder& builder, Props& props, const Annex& annex) {
    Props frame;
    frame.x = annex.left;
    frame.y = props.y;
    frame.width = annex.columns;
    frame.height = static_cast<int>((annex.line - props.y) / kTile) + 1;
    const double middle = props.x + props.width * kTile / 2.0;
    // It is as deep as the wall of the room is at the edge where its front has the same line. If it were deeper, the way on it would fill the
    // gaps between its merlons.
    const Rampart own(builder, props, false);
    const int line = frame.height - 1;
    int top = line - 1;
    for (const Run& run : own.souths_) {
        const int column = run.first == 0 ? 0 : run.end - 1;
        while (run.line == line && own.is_wall(column, top - 1)) top--;
    }
    Rampart(builder, frame, annex, top, annex.mirror != 0 ? 2 * annex.mirror - middle : middle).build();
    for (Props::Raised raised : frame.raised) {
        if (annex.mirror != 0) raised.x = 2 * annex.mirror - raised.x;
        raised.high += annex.z;
        props.raise(raised);
    }
}

Corner Rampart::placed(Corner corner) const {
    corner.z += static_cast<float>(z_);
    if (mirror_ == 0) return corner;
    corner.x = static_cast<float>(mirror_ * 2) - corner.x;
    const uint32_t across = corner.colour & 0xff;
    corner.colour = (corner.colour & ~0xffu) | (across ? 256 - across : 255);
    return corner;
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
    std::vector<Strip> strips = {
        {rib(kFace, kFaceTop, 0.45), rib(kFace, kFaceTop + 5, 0.95), 0},
        {rib(kFace, kFaceTop + 5, 0.95), rib(kFace, slope, 0.85), 0},
        {rib(kFace, slope, 0.75), edge, 0.6},
        {edge, foot, 0},
        {rib(kEdge, Stones::kDeep, 1), rib(kEdge, kFaceTop, 0.9), 0},
        {{kEdge - Stones::kDeep, high(Stones::kDeep), 0, 1}, rib(kEdge, Stones::kDeep, 1), 1},
    };
    // Who stands close before it looks up below the coping. Else the sky would be there, in a line.
    if (AllAround::is_on()) strips.insert(strips.begin() + 4, {rib(kEdge, kFaceTop, 0.45), rib(kFace, kFaceTop, 0.35), 0});
    return strips;
}

// --- Faces -----------------------------------------------------------------------------------------------------------

void Rampart::add(const Area& part, const Point (&at)[4], double across, double down, double up, int flags) {
    const double level = std::sqrt(1 - up * up);
    const PropBuilder::Look look{across * level, down * level, 1, Matter::kWet | flags};
    const double u = static_cast<double>(Props::kOnCanvas) + Atlas::kRampart + part.x, v = Atlas::kRoofsTop + part.y;
    Corner corners[4];
    for (int i = 0; i < 4; i++) {
        const Point point = is_annex_ && i >= 2 ? above_ground(at[i - 2], at[i]) : at[i];
        corners[i] = placed(PropBuilder::corner(point.x, point.y, point.z, look, point.light, u + point.column, v + point.row));
    }
    builder_.add({group(), row_, PropBuilder::kBodyTurn, static_cast<double>(count_++), 0, foot_}, corners);
}

double Rampart::ground_at(double x, double y) const { return is_annex_ ? Valley::ground(mirror_ == 0 ? x : 2 * mirror_ - x, y) - z_ : -kPast; }

Rampart::Point Rampart::above_ground(const Point& from, const Point& to) const {
    const double ground = ground_at(to.x, to.y);
    Point end = to;
    if (to.z >= from.z) return end;
    if (to.z <= 0) end.z = std::min(to.z, ground);  // where the ground is lower the foot goes on down to it
    const double part = std::clamp((from.z - ground) / (from.z - end.z), 0.0, 1.0);
    const auto on = [&](double Point::*of) { end.*of = from.*of + (end.*of - from.*of) * part; };
    for (double Point::*const of : {&Point::x, &Point::y, &Point::z, &Point::column, &Point::row, &Point::light}) on(of);
    return end;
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

// Whether a side is turned to the eye, which looks down from the south above the middle of the room. A low camera is further away, and one that goes around
// the player comes to all of them.
bool Rampart::is_seen(double x, double across, double down, double up) const {
    if (AllAround::is_on()) return true;
    constexpr double kAside = 0.0032, kFar = 0.0006, kSouth = 0.67;
    const double aside = across * (eye_ - x);
    return aside * kAside + down * kSouth + up > 0.02 || (builder_.is_low() && aside * kFar + down + up > 0.02);
}

// The soft shade beside something that stands out from a wall.
void Rampart::add_dark(double x0, double x1, double y, double low, double high, double dark) {
    Corner corners[4];
    for (int i = 0; i < 4; i++) {
        const PropBuilder::Look look{i % 2 ? 1.0 : -1.0, i / 2 ? 1.0 : -1.0, 1, Matter::kShade};
        const double x = i % 2 ? x1 : x0;
        corners[i] = placed(PropBuilder::corner(x, y, i / 2 ? std::clamp(ground_at(x, y), low, high) : high, look, dark, 0, 0));
    }
    builder_.add({group(), row_, PropBuilder::kBodyTurn, static_cast<double>(count_++), 0, foot_}, corners);
}

// --- Walls -----------------------------------------------------------------------------------------------------------

// Where something is that stands out so far. At a corner both walls meet there.
double Rampart::along(const Run& run, double at, double out) {
    if (at <= run.first) return run.first * kTile + (run.open_first ? -kPast : run.closed_first ? out : -out);
    if (run.into_tower) return std::min(at, run.end - kTowerIn / kTile) * kTile;
    if (at >= run.end) return run.end * kTile + (run.open_end ? kPast : run.closed_end ? -out : out);
    return at * kTile;
}

void Rampart::add_wall(const Run& run, bool east) {
    const double line = run.line * kTile;
    const int pieces = pieces_of((run.end - run.first) * kTile);
    // Only the wall of the room itself has the cracked place, so beyond that the picture goes back before it.
    const auto column = [&](double at) {
        constexpr double kBeforeCrack = 176;
        const double part = std::fmod(at + kPast, 2 * kBeforeCrack);
        return !is_annex_ ? at + kPast : part < kBeforeCrack ? part : 2 * kBeforeCrack - part;
    };
    add_strips(east ? Stones::kSide : Stones::kFront, strips_of(Stones::kWall), pieces, [&](int i, double out) {
        const double at = along(run, run.first + static_cast<double>(i) * (run.end - run.first) / pieces, out);
        if (east) return Place{props_.x + line + out, props_.y + at, 1, 0, at - run.first * kTile + Stones::kMargin};
        return Place{props_.x + at, props_.y + line + out, 0, 1, column(at)};
    });
}

// Where the guards walk.
void Rampart::add_way() {
    const double z = height_of(Stones::kWall), again = Stones::kWalk.width;
    // An eye behind the player sees from below what stands out over the coping: the edge of the way, and its square corner beside a round tower.
    constexpr double kUnderCoping = 1;
    const bool is_around = AllAround::is_on();
    const auto up_to_tower = [&](int row, int first, double right) {
        for (const Run& run : souths_) {
            const int before = run.line - row;
            if (run.into_tower && first < run.end && (before == 1 || before == 2)) right = std::min(right, (run.end - 3.0 + before) * kTile);
        }
        return right;
    };
    for (int row = 0; row < props_.height; row++) {
        for (int column = 0; column < props_.width; column++) {
            if (!is_wall(column, row)) continue;
            const int first = column;
            while (!is_around && is_wall(column + 1, row) && (column + 1) % 2) column++;
            const double beside = !is_around || is_wall(column + 1, row) ? 0 : kUnderCoping, below = !is_around || is_wall(column, row + 1) ? 0 : kUnderCoping, deep = kTile - below;
            const double inner = !is_around || beside > 0 || below > 0 || is_wall(column + 1, row + 1) ? 0 : -kEdge;  // where the copings of two walls meet
            const double left = first ? first * kTile : -kPast, right = up_to_tower(row, first, (column + 1) * kTile + (column + 1 < props_.width ? -beside : kPast));
            const double y = props_.y + row * kTile, v = std::fmod(row * kTile, Stones::kWalk.height);
            for (double from = left; from < right; from += kPiece) {
                const double wide = std::min(kPiece, right - from), x = props_.x + from, u = std::fmod(from + again, again);
                add(Stones::kWalk, {{x, y, z, u, v, 1}, {x + wide, y, z, u + wide, v, 1}, {x, y + deep, z, u, v + deep, 1},
                                    {x + wide - inner, y + deep - inner, z, u + wide - inner, v + deep - inner, 1}}, 0, 0, 1);
            }
        }
    }
}

// Every sixth merlon has one below it. They end at the coping with a slope.
void Rampart::add_buttresses(const Run& run) {
    constexpr double kOut = 1.2, kHalf = Stones::kButtress.width / 2.0, kOfTower = 24;  // so much of the wall's end is in the tower
    const int rows = Stones::kButtress.height, cap = Stones::kButtressCap;
    const std::vector<Strip> strips = {
        {{kFace, rows * kPropRise, 0, 1}, {kOut, (rows - cap) * kPropRise, cap, 1}, 0.6},
        {{kOut, (rows - cap) * kPropRise, cap, 0.95}, {kOut, 0, rows, 0.55}, 0},
    };
    for (int number = -1; number * kBetween < props_.width * kTile; number++) {
        const double middle = kFirst + number * kBetween;
        if (number % kButtressEvery != kButtressEvery - 1 || middle - kHalf < run.first * kTile + 2 || middle + kHalf > run.end * kTile - (run.into_tower ? kOfTower : 2)) continue;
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

void Rampart::add_merlon(double x, double y, double z, double across, double down, double wide, double deep) {
    const double high = Stones::kMerlon.height * kPropRise;
    if (down == 1) props_.raise({x, y - deep / 2, wide / 2, deep / 2, z + high, false});
    add_block({x, y, z, across, down, wide, deep, high});
}

// All of them show the same stones, and a lower one only the upper part.
void Rampart::add_block(const Block& block) {
    const double x = block.x, y = block.y, z = block.z, across = block.across, down = block.down, wide = block.wide, deep = block.deep;
    const int kind = static_cast<int>(chance(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), 151) * Stones::kMerlons);
    Area front = Stones::kMerlon, top = Stones::kMerlonTop;
    front.x += kind * Stones::kNextMerlon;
    top.x += kind * Stones::kNextMerlon;
    const double high = z + block.high, right_x = down, right_y = -across;
    const auto point = [&](double aside, double in, double height, double column, double row, double light) {
        return Point{x + right_x * aside - across * in, y + right_y * aside - down * in, height, column, row, light};
    };
    const double half = wide / 2, rows = block.high / kPropRise;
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

// The place that gives way once more, as it is when somebody has blown it open. It lies over the wall, which is always built as if it were whole, and
// is only drawn when there is a hole (standing.h). Beside that lie some of the stones.
void Rampart::add_breach(const Run& run) {
    const double first = Stones::kBreachFrom - kPast, line = run.line * kTile;
    if (is_annex_ || first < run.first * kTile || first + Stones::kBreach.width > run.end * kTile) return;
    is_breach_ = true;
    std::vector<Strip> strips = strips_of(Stones::kWall);
    strips.erase(strips.begin() + 4, strips.end());  // the coping stays
    for (Strip& strip : strips) strip.from.row -= kFaceTop, strip.to.row -= kFaceTop;
    const int pieces = pieces_of(Stones::kBreach.width);
    add_strips(Stones::kBreach, strips, pieces, [&](int i, double out) {
        const double at = static_cast<double>(i) * Stones::kBreach.width / pieces;
        return Place{props_.x + first + at, props_.y + line + out, 0, 1, at};
    });
    struct Stone {
        double x, y, turn, wide, deep, high;  // from the foot of the hole's middle, and the turn in degrees
    };
    constexpr Stone kStones[] = {{20, 4.5, -18, 5.5, 4, 3.4}, {-16, 5.5, 12, 7, 5, 4.6}, {14.5, 7, 16, 6.5, 4.5, 4.2}, {-22, 8, -28, 5, 4, 2.8}, {-13, 10, 34, 4, 3, 2}, {18, 11, -38, 4, 3, 1.8}};
    const double middle = props_.x + first + Stones::kBreach.width / 2.0;
    for (const Stone& stone : kStones) {
        const double x = middle + stone.x, y = props_.y + line + stone.y, turn = stone.turn * kPi / 180, wide = stone.wide * 0.85, deep = stone.deep * 0.95;
        Corner corners[4];
        for (int i = 0; i < 4; i++) {
            const double aside = i % 2 ? 1 : -1, down = i / 2 ? 1 : -1;
            corners[i] = PropBuilder::corner(x + aside * wide, y - stone.deep / 2 + down * deep, 0.1, {aside, down, 1, Matter::kShade}, 0.8, 0, 0);
        }
        builder_.add({group(), row_, PropBuilder::kBodyTurn, static_cast<double>(count_++), 0, foot_}, corners);
        add_block({x, y, 0, std::sin(turn), std::cos(turn), stone.wide, stone.deep, stone.high});
    }
    is_breach_ = false;
}

// Where ivy may hang: not on the tower, and not close to the cracked place. Whoever looks for that has to see it as well as before, and torches burn there.
void Rampart::note_copings(const Run& run) {
    constexpr double kAway = 18, kBesideTower = kTowerIn + kTowerWide + 1;
    if (is_annex_) return;
    const double left = run.open_first ? -kPast : run.first * kTile + 2, right = run.open_end ? props_.width * kTile + kPast : run.end * kTile - (run.closed_end ? 2 : kBesideTower);
    const double crack = Stones::kBreachFrom - kPast, y = props_.y + run.line * kTile + kEdge, z = height_of(Stones::kWall);
    const bool is_cracked = crack >= run.first * kTile && crack + Stones::kBreach.width <= run.end * kTile;
    const auto note = [&](double from, double to) {
        if (to > from) props_.copings.push_back({props_.x + from, props_.x + to, y, z});
    };
    note(left, is_cracked ? crack - kAway : right);
    if (is_cracked) note(crack + Stones::kBreach.width + kAway, right);
}

// --- The tower -------------------------------------------------------------------------------------------------------

void Rampart::add_tower(double x, double y) {
    constexpr int kPieces = 16, kMerlons = 8;
    constexpr double kAround = 100, kWideMerlon = 8.4, kDeep = 4.6;  // degrees to both sides of the south that can be seen
    const std::vector<Strip> strips = strips_of(Stones::kTall);
    // An eye behind him sees it from its other sides, too. There its picture goes back.
    const bool is_round = AllAround::is_on();
    const int pieces = is_round ? 2 * kPieces : kPieces;
    const auto part_of = [&](double turn) {
        const double part = turn / kPi + 0.5;
        return !is_round ? part : part < 0 ? -part : part > 1 ? 2 - part : part;
    };
    const auto around = [&](double turn, double out, double column) {
        const double across = std::sin(turn), down = std::cos(turn), far = kTowerWide + out;
        return Place{x + across * far, y + down * far, across, down, column};
    };
    const double half = Stones::kTower.width;
    add_dark(x - kTowerWide - 7, x, y + kTowerIn, -10, height_of(Stones::kWall) + 6, 0.55);
    add_strips(Stones::kTower, {strips.begin(), strips.end() - 1}, pieces, [&](int i, double out) {
        const double turn = (2.0 * i / pieces - 1) * (is_round ? 180 : kAround) * kPi / 180;
        return around(turn, out, part_of(turn) * half);
    });
    // Its corners would stand out over the round coping for an eye below that.
    const double z = height_of(Stones::kTall), wide = is_round ? 12 : Stones::kFloor.width / 2.0 - 5, first = Stones::kFloor.width / 2.0 - wide, last = first + 2 * wide;
    add(Stones::kFloor, {{x - wide, y - wide, z, first, first, 0.9}, {x + wide, y - wide, z, last, first, 0.9}, {x - wide, y + wide, z, first, last, 0.8}, {x + wide, y + wide, z, last, last, 0.8}}, 0, 0, 1);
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
    add_foot(x + 1, y + 2, kTowerWide + 6, kTowerWide + 5, 210, true);
    props_.raise({x, y, kTowerWide, kTowerWide, z, true});
}

// --- What water does -------------------------------------------------------------------------------------------------

namespace {

struct Spot {
    double x, y;
};
// A place of a thread on the face, in pixels of its picture, and the way that it goes on from there.
struct Drip {
    double across, row, way_across, way_row;
};

// Water never turns around a corner at once: it rounds them, and on its way down it wanders a little.
std::vector<Drip> smoothed(const RampartStones::Thread& thread, int number) {
    constexpr double kRound = 2.4, kEvery = 2.5;
    std::vector<Spot> way;
    const auto place = [&](size_t i) { return Spot{thread[i].across + 0.5, thread[i].row + 0.5}; };
    for (size_t i = 0; i < thread.size(); i++) {
        const Spot here = place(i);
        if (i == 0 || i + 1 == thread.size()) {
            way.push_back(here);
            continue;
        }
        const Spot before = place(i - 1), after = place(i + 1);
        const double back = std::hypot(before.x - here.x, before.y - here.y), on = std::hypot(after.x - here.x, after.y - here.y);
        const double from = std::min(kRound, back / 2) / std::max(back, 0.01), to = std::min(kRound, on / 2) / std::max(on, 0.01);
        const Spot first{here.x + (before.x - here.x) * from, here.y + (before.y - here.y) * from}, last{here.x + (after.x - here.x) * to, here.y + (after.y - here.y) * to};
        for (const double part : {0.0, 0.33, 0.67, 1.0}) {
            const double left = 1 - part;
            way.push_back({first.x * left * left + here.x * 2 * left * part + last.x * part * part, first.y * left * left + here.y * 2 * left * part + last.y * part * part});
        }
    }
    std::vector<Drip> drips;
    for (size_t i = 0; i + 1 < way.size(); i++) {
        const double far = std::hypot(way[i + 1].x - way[i].x, way[i + 1].y - way[i].y);
        const int pieces = std::max(static_cast<int>(far / kEvery), 1);
        for (int piece = 0; piece < pieces; piece++) {
            const double part = static_cast<double>(piece) / pieces, row = way[i].y + (way[i + 1].y - way[i].y) * part;
            drips.push_back({way[i].x + (way[i + 1].x - way[i].x) * part + 0.35 * std::sin(row * 0.55 + number * 2.1), row, 0, 1});
        }
    }
    drips.push_back({way.back().x, way.back().y, 0, 1});
    for (size_t i = 0; i < drips.size(); i++) {
        const Drip &before = drips[i ? i - 1 : 0], &after = drips[std::min(i + 1, drips.size() - 1)];
        const double across = after.across - before.across, down = after.row - before.row, far = std::max(std::hypot(across, down), 0.01);
        drips[i].way_across = across / far;
        drips[i].way_row = down / far;
    }
    return drips;
}

}  // namespace

// Threads of water. Their corners say how far they are from its middle, from -1 to 1, and how long its way was up to there.
void Rampart::add_threads(const Run& run) {
    constexpr int kEach = 96;
    const std::vector<Strip> strips = strips_of(Stones::kWall);
    const double first = run.open_first ? -kPast : run.first * kTile + 6, end = run.open_end ? props_.width * kTile + kPast : run.end * kTile - (run.into_tower ? kTowerIn : 6);
    const double line = run.line * kTile;
    const Area nowhere{-Atlas::kRampart, -Atlas::kRoofsTop, 0, 0};
    // Where a row of the picture is on the wall
    const auto on_wall = [&](double across, double row, double u, double v) {
        const Strip* found = &strips[0];
        for (const Strip& strip : strips) {
            if (strip.up != 1 && strip.from.out != kEdge && row >= strip.from.row) found = &strip;
        }
        const double part = std::clamp((row - found->from.row) / (found->to.row - found->from.row), 0.0, 1.0);
        return Point{props_.x + across - kPast, props_.y + line + found->from.out + (found->to.out - found->from.out) * part,
                     found->from.high + (found->to.high - found->from.high) * part, u, v, 1};
    };
    int number = 0;
    for (const Stones::Thread& thread : Stones::threads()) {
        double length = ++number * kEach;
        if (thread.front().across - kPast < first || thread.front().across - kPast > end) continue;
        const std::vector<Drip> drips = smoothed(thread, number);
        Point left{}, right{};
        for (size_t i = 0; i < drips.size(); i++) {
            const Drip& drip = drips[i];
            if (i > 0) length += std::hypot(drip.across - drips[i - 1].across, drip.row - drips[i - 1].row);
            // Here it is a thread, and there it spreads.
            const double wide = (0.45 + 0.60 * chance(number, static_cast<int>(i) / 3, 157)) * std::min(1.0, 0.3 + 0.25 * static_cast<double>(i));
            const Point next_left = on_wall(drip.across - drip.way_row * wide, drip.row + drip.way_across * wide, -1, length);
            const Point next_right = on_wall(drip.across + drip.way_row * wide, drip.row - drip.way_across * wide, 1, length);
            if (i > 0) add(nowhere, {left, right, next_left, next_right}, 0, 1, 0, kFlames);
            left = next_left;
            right = next_right;
        }
    }
}

void Rampart::add_shade(const Run& run, bool east) {
    constexpr double kEvery = 16, kHalf = 20, kDeep = 5;
    const double first = run.open_first ? -kPast : run.first * kTile, end = run.open_end ? props_.width * kTile + kPast : run.end * kTile;
    for (double at = first + kEvery / 2; at < end; at += kEvery) {
        const double line = run.line * kTile + 1;
        if (east) add_foot(props_.x + line, props_.y + at, kDeep, kHalf, 190, false);
        else add_foot(props_.x + at, props_.y + line, kHalf, kDeep, 190, false);
    }
}

void Rampart::add_foot(double x, double y, double wide, double deep, int dark, bool round) {
    builder_.add_foot(row_, mirror_ == 0 ? x : 2 * mirror_ - x, y, z_, wide, deep, dark, round);
}

// --- All of it -------------------------------------------------------------------------------------------------------

// From the back to the front. What is further south comes later, and the tower stands before both of its walls.
void Rampart::build() {
    foot_ = row_;
    const auto has_tower = [&](const Run& run) { return has_tower_ && !run.open_end && !run.closed_end; };
    for (Run& run : souths_) {
        run.into_tower = AllAround::is_on() && has_tower(run);
        for (Run& side : easts_) side.into_tower = side.into_tower || (run.into_tower && side.end == run.line && side.line == run.end);
    }
    if (AllAround::is_on()) note_walls();
    builder_.stay(true);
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
        add_breach(run);
        note_copings(run);
        if (has_tower(run)) add_tower(props_.x + run.end * kTile - kTowerIn, props_.y + run.line * kTile - kTowerIn);
    }
    builder_.stay(false);
}

// For the eye behind the player, which comes nearer or climbs before it looks into a wall. It follows him to the hole in there.
void Rampart::note_walls() {
    constexpr double kMiddle = Stones::kBreachFrom - kPast + Stones::kBreach.width / 2.0;
    if (is_annex_) return;
    props_.walled.assign(solid_.size(), Props::kNoWall);
    for (size_t at = 0; at < solid_.size(); at++) {
        const double column = static_cast<double>(at % static_cast<size_t>(props_.width)) * kTile;
        if (solid_[at]) props_.walled[at] = column < kMiddle + Stones::kHoleHalf && column + kTile > kMiddle - Stones::kHoleHalf ? Props::kMayOpen : Props::kWalled;
    }
}

}  // namespace beyond
