#include "view/switch_walls.h"

#include <algorithm>
#include <cmath>

#include "view/arcade_joinery.h"
#include "view/paint_box.h"
#include "view/props.h"

namespace beyond {

namespace {

// A place on the line that one sees where the wall is cut across: how far inside of its picture, how high, and which way it faces there: to the outside (1), up (0)
// or to the inside (-1). `open` is how much light gets there from above.
struct Point {
    double inside, high, out, open;
};
using Line = std::vector<Point>;

// What goes around the wall along such a line, from the outside to the inside. A piece has only the ends that belong to it.
class Bands {
public:
    struct Paint {
        double column, row;  // of its picture, or of the paint box
        Matter::Kind matter;
        bool shines = false;  // it shows the lamps, small and nearly white (find_small_light)
    };
    Bands(const SwitchWall& wall, const SolidPlace& place, bool fine, std::vector<Corner>& to) : wall_(wall), place_(place), fine_(fine), to_(to) {}

    // `middle` is that of its round corners, as far inside. What is further inside than that has sharp ones.
    void add(const Line& line, const Paint& paint, double middle = 0);
    void add_top(double inside, double high, const Paint& paint);

private:
    // A corner of the wall, and a way that it faces there
    struct Turn {
        bool is_right, is_near;
        Dot way;
        bool ends = false;  // the next one belongs to another side
    };
    std::vector<Turn> turns(bool round) const;
    Dot spot(const Turn& turn, double inside, double middle) const;
    // A face between two places on one of its lines, from the left to the right, and the same two on another one. Long ones are cut, for the lighter qualities
    // into shorter pieces: these reckon light at corners only, and in a dark room it falls from bright to black within a few steps.
    void put(const Dot (&high)[2], const Point& upper, const Dot (&low)[2], const Point& lower, const Dot (&ways)[2], const Paint& paint);

    double longest() const { return fine_ ? 24 : 16; }

    const SwitchWall& wall_;
    const SolidPlace& place_;
    const bool fine_;
    std::vector<Corner>& to_;
};

// From the far left corner over the near ones and back: whoever stands before a side has the next corner to the right.
std::vector<Bands::Turn> Bands::turns(bool round) const {
    constexpr double kQuarter = 1.5707963267948966;
    constexpr Dot kWays[] = {{0, -1}, {-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    const int steps = round && fine_ ? 2 : 1;
    std::vector<Turn> all;
    for (int corner = 0; corner < 4; corner++) {
        const bool is_right = corner >= 2, is_near = corner == 1 || corner == 2;
        if (is_near ? !wall_.last : !wall_.first) {
            all.push_back({is_right, is_near, {is_right ? 1.0 : -1.0, 0}, is_right != is_near});
            continue;
        }
        for (int step = 0; step <= steps; step++) {
            const double from = std::cos(kQuarter * step / steps), till = std::sin(kQuarter * step / steps);
            all.push_back({is_right, is_near, {kWays[corner].x * from + kWays[corner + 1].x * till, kWays[corner].y * from + kWays[corner + 1].y * till}});
        }
    }
    return all;
}

// Rows are counted from its near end to the far one.
Dot Bands::spot(const Turn& turn, double inside, double middle) const {
    const double to = std::max(middle, inside), round = to - inside, x = (turn.is_right ? wall_.wide - to : to) + turn.way.x * round;
    if (turn.is_near) return {x, wall_.last ? turn.way.y * round - to : -2};
    return {x, (wall_.first ? to + turn.way.y * round : SwitchWall::kJoint - 0.5) - wall_.rows};
}

void Bands::put(const Dot (&high)[2], const Point& upper, const Dot (&low)[2], const Point& lower, const Dot (&ways)[2], const Paint& paint) {
    const double size = std::max(std::hypot(low[1].x - low[0].x, low[1].y - low[0].y), std::hypot(high[1].x - high[0].x, high[1].y - high[0].y));
    if (size < 0.001) return;
    const int pieces = static_cast<int>(std::ceil(size / longest()));
    const bool boxed = paint.column >= static_cast<double>(Props::kOnCanvas);
    const float u = static_cast<float>(boxed ? paint.column : place_.u + paint.column), v = static_cast<float>((boxed ? paint.row : place_.v + paint.row) + Modeller::kPlain);
    const auto add = [&](const Dot (&line)[2], const Point& point, int number, const Dot& way) {
        // Its left edge leans to the front a little where it is worn, as the front one does. So both show a lamp along all of their length, as in the drawing.
        const double leans = 0.21 * std::max(-way.x, 0.0) * std::clamp(std::min(20 * point.out, 2 - 2 * point.out), 0.0, 1.0), part = static_cast<double>(number) / pieces;
        const double x = line[0].x + (line[1].x - line[0].x) * part, y = line[0].y + (line[1].y - line[0].y) * part;
        to_.push_back({static_cast<float>(place_.x + x), static_cast<float>(place_.y + y), static_cast<float>(place_.z + point.high),
                       body_colour(way.x * point.out, way.y * point.out + leans, 255 * point.open, paint.matter) | (paint.shines ? 1u << 16 : 0), u, v});
    };
    for (int piece = 0; piece < pieces; piece++) {
        add(high, upper, piece, ways[0]);
        add(high, upper, piece + 1, ways[1]);
        add(low, lower, piece, ways[0]);
        add(low, lower, piece + 1, ways[1]);
    }
}

void Bands::add(const Line& line, const Paint& paint, double middle) {
    const std::vector<Turn> around = turns(middle > line.front().inside);
    for (size_t i = 0; i + 1 < line.size(); i++) {
        for (size_t k = 0; k < around.size(); k++) {
            const Turn &from = around[k], &till = around[(k + 1) % around.size()];
            if (from.ends) continue;
            put({spot(from, line[i + 1].inside, middle), spot(till, line[i + 1].inside, middle)}, line[i + 1], {spot(from, line[i].inside, middle), spot(till, line[i].inside, middle)}, line[i],
                {from.way, till.way}, paint);
        }
    }
}

void Bands::add_top(double inside, double high, const Paint& paint) {
    const Point level{inside, high, 0, 1};
    const Dot far[] = {spot({false, false, {}}, inside, 0), spot({true, false, {}}, inside, 0)}, near[] = {spot({false, true, {}}, inside, 0), spot({true, true, {}}, inside, 0)};
    const int rows = static_cast<int>(std::ceil((near[0].y - far[0].y) / longest()));
    const auto at = [&](int row, int side) { return Dot{far[side].x, far[side].y + (near[side].y - far[side].y) * row / rows}; };
    for (int row = 0; row < rows; row++) put({at(row, 0), at(row, 1)}, level, {at(row + 1, 0), at(row + 1, 1)}, level, {{0, 0}, {0, 0}}, paint);
}

// The edge of what is level at such a height: from upright a small bend, and from there a wide one like that of a cushion. Along that a face turns as evenly as its light does
// between two of its corners, so it needs few of them: one where a lamp shows in it (16). At its end it is not quite level yet, because its left side still leans to the front (put).
void add_edge(Line& to, double inside, double high) {
    constexpr double kDegree = 3.14159265358979323846 / 180, kFirst = 0.15, kSteep = 35, kLast = 3;
    const double wide = (SwitchWall::kWorn - kFirst) / std::sin(kSteep * kDegree), narrow = kFirst / (1 - std::sin(kSteep * kDegree));
    const double drop = wide * (1 - std::cos(kSteep * kDegree)), foot = high - drop - narrow * std::cos(kSteep * kDegree);
    to.push_back({inside, foot, 1, 0.9});
    for (const double angle : {35.0, 16.0}) to.push_back({inside + SwitchWall::kWorn - wide * std::sin(angle * kDegree), high - wide * (1 - std::cos(angle * kDegree)), std::sin(angle * kDegree), 1});
    to.push_back({inside + SwitchWall::kWorn, high, std::sin(kLast * kDegree), 1});
}

// `fine` as in Bands
void build(const SwitchWall& wall, bool fine, Bands& bands) {
    // A place of the picture that has the same colour in all of its frames: that of its top. The paint box has the dark in the slot.
    const Bands::Paint enamel{7.5, 6.5, Matter::kGlaze}, worn{7.5, 6.5, Matter::kGlaze, true};
    const Modeller::Paint black = painted(PaintBox::kCoal, Matter::kRough);
    constexpr double kFlush = SwitchWall::kFlush, kIn = SwitchWall::kMargin, kSlot = 3;
    if (fine) bands.add({{0, 0, 1, 0.45}, {0, kFlush - 0.35, 1, 0.8}, {0.35, kFlush, 0, 1}, {kSlot - 0.25, kFlush, 0, 1}, {kSlot, kFlush - 0.25, -1, 0.7}, {kSlot, 0, -1, 0.2}}, enamel);
    // A bevel a third of a pixel wide is one with the side below it where long sides have more pieces. So these take no more faces than the fine ones.
    else bands.add({{0, 0, 1, 0.45}, {0.2, kFlush, 0, 1}, {kSlot - 0.15, kFlush, 0, 1}, {kSlot, 0, -1, 0.2}}, enamel);
    bands.add({{kSlot, 0.01, 0, 0.5}, {kIn + 0.6, 0.01, 0, 0.5}}, {black.column, black.row, black.matter});
    const double high = wall.high();
    Line side{{kIn, 0, 1, 0.35}}, edge;
    add_edge(edge, kIn, high);
    side.push_back(edge.front());
    bands.add(side, enamel, kIn + 1);
    bands.add(edge, worn, kIn + 1);
    bands.add_top(kIn + SwitchWall::kWorn, high, enamel);
}

}  // namespace

// Nobody sees one that lies in the floor, so whatever is between is on its way up.
void SwitchWall::Rising::begin(double now) {
    picture = now;
    until = kUp;
    high = now >= kUp ? kUp : std::max(now - 1, 0.0);
}

void SwitchWall::Rising::go_on(double now, int steps) {
    constexpr double kPace = 1.0 / 3;  // it has twelve steps for four pictures, because one sees that it moves with the first new one
    if (now > picture || now >= kUp) until = kUp;
    else if (now < picture) until = 0;
    picture = now;
    high = std::clamp(until, high - kPace * steps, high + kPace * steps);
}

int SwitchWall::Rising::raised() const { return std::clamp(static_cast<int>(std::lround(high * kSteps / kUp)), 1, kSteps); }

void add_switch_wall(const SwitchWall& wall, const SolidPlace& place, bool fine, ShapeFaces& to) {
    const auto make = [&](bool is_fine, std::vector<Corner>& corners) {
        Bands bands(wall, place, is_fine, corners);
        build(wall, is_fine, bands);
    };
    ShapeFaces rough;
    make(fine, to.seen);
    make(false, rough.seen);
    finish_joinery(rough, to, 0);  // Its edges are narrow all around, and behind Link one sees all of them.
    const double wide = wall.wide / 2.0 - 1, deep = wall.rows / 2.0 - 1;
    to.feet.push_back({place.x + wall.wide / 2.0, place.y - wall.rows / 2.0, place.z, wide, deep, false});
}

}  // namespace beyond
