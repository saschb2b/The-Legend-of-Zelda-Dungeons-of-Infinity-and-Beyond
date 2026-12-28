// Crowns that are carved out of flat faces, so that they are there in every quality. The sewers and the ruins have blocks between two raised
// edges, each with a square eye and a boss on either side of it, houses of blue stone have a ring on each, and Moldorm's tower has large rocks
// whose points hang over the room.
#include <array>
#include <cmath>
#include <initializer_list>

#include "view/chance.h"
#include "view/wall_courses.h"

namespace beyond {

namespace {

constexpr double kWide = 16;  // of a block in the game's drawing, in its pixels
constexpr int kAround = 8;

// On the front of a block: to the right of its middle, and over its foot
struct Dot { double x, y; };
struct Ring { std::array<Dot, kAround> dots; double out, open; };

// A rectangle whose corners are cut off
Ring ring(const Dot& middle, double wide, double high, double cut, double out, double open) {
    const double across = wide - cut, up = high - cut;
    const auto at = [&](double x, double y) { return Dot{middle.x + x, middle.y + y}; };
    return {{at(-across, -high), at(across, -high), at(wide, -up), at(wide, up), at(across, high), at(-across, high), at(-wide, up), at(-wide, -up)}, out, open};
}

}  // namespace

// Puts faces on the front of one block, which is so many pixels high in the drawing.
class WallCourses::Carver {
public:
    Carver(const WallCourses& walls, const Run& run, const WallCourse& course, const Place& place, double lit, double high, std::vector<Corner>& corners)
        : run_(run), course_(course), place_(place), lit_(lit), high_(high), corners_(corners) {
        for (int tone = 0; tone < kTones; tone++) tones_[tone] = walls.colour_of(run, place.from + wide_ / 2, own_tone(walls.grid_.wall_kind, tone));
    }

    // So far does a place stand out, and so much of the light from above gets there.
    Node node(const Dot& dot, double out, double open) const {
        const double part = run_.risen(course_.low + (course_.high - course_.low) * dot.y / high_), along = dot.x / kWide + 0.5, more = (course_.out + out) * ahead_;
        Node made;
        made.back = run_.lean * part - more;
        made.z = run_.high * part + (course_.out + out) * raised_;
        // At the ends of a wall it goes along with what it meets there.
        const double first = place_.first ? run_.begins(run_.other * part - more, made.z) - place_.from : 0, last = place_.last ? run_.ends(run_.other * part - more, made.z) - place_.to : 0;
        made.along = place_.from + wide_ * along + first * (1 - along) + last * along;
        made.open = open * (run_.part == WallPart::kLow ? 0.62 + 0.38 * part : 0.50 + 0.50 * std::sqrt(part));
        made.across = along;
        made.up = 0.5 * dot.y / high_;
        return made;
    }
    // A place anywhere: from the middle of the block, behind the foot of the wall and over it. `up` is where on its stone it is (Node).
    Node at(double x, double back, double z, double open, double up) const {
        const double along = x / kWide + 0.5, behind = back + (run_.other - run_.lean) * z / run_.high;
        const double first = place_.first ? run_.begins(behind, z) - place_.from : 0, last = place_.last ? run_.ends(behind, z) - place_.to : 0;
        return {place_.from + wide_ * along + first * (1 - along) + last * along, back, z, {}, open, std::clamp(along, 0.0, 1.0), up};
    }
    // A flat one, in a tone of the wall. Three corners make a triangle.
    void add(std::initializer_list<Node> nodes, int tone) const { add(nodes, tones_[tone]); }
    void add(std::initializer_list<Node> nodes, const Stone::Colour& colour) const {
        constexpr double kHidden = -0.3, kFlat = 1e-6;  // what looks away from us so far is never seen
        std::array<Node, 4> around;
        for (size_t i = 0; i < 4; i++) around[i] = nodes.begin()[std::min(i, nodes.size() - 1)];
        const auto spot = [](const Node& at) { return Vector{at.along, -at.back, at.z}; };
        Vector faces = unit(cross(spot(around[2]) - spot(around[0]), spot(around[3]) - spot(around[1])));
        const double outwards = faces.y * ahead_ + faces.z * raised_;
        if (outwards < -kFlat || (outwards < kFlat && faces.z < 0)) faces = faces * -1.0;  // one straight out of the wall looks up
        const double south = run_.way == kSouth ? faces.y : run_.way == kNorth ? -faces.y : faces.x;
        if (!run_.around && south * 0.56 + faces.z * 0.83 < kHidden) return;
        for (Node& at : around) {
            at.normal = faces;
            corners_.push_back(corner(run_, colour, lit_, at, true));
        }
    }
    // Those between two rings, but not the two of a corner that is lost
    void add_sides(const Ring& low, const Ring& high, int tone, int lost) const {
        for (size_t i = 0; i < kAround; i++) {
            const size_t next = (i + 1) % kAround;
            if (static_cast<int>(i / 2) == lost) continue;
            add({node(low.dots[i], low.out, low.open), node(low.dots[next], low.out, low.open), node(high.dots[next], high.out, high.open), node(high.dots[i], high.out, high.open)}, tone);
        }
    }
    void add_front(const Ring& of, int tone) const {
        for (size_t i = 1; i + 2 < kAround; i += 2) {
            add({node(of.dots[0], of.out, of.open), node(of.dots[i], of.out, of.open), node(of.dots[i + 1], of.out, of.open), node(of.dots[i + 2], of.out, of.open)}, tone);
        }
    }
    // A plate with soft edges
    void add_slab(double left, double foot, double right, double top, double soft, double out, int side, int front) const {
        const Dot outer[4] = {{left, foot}, {right, foot}, {right, top}, {left, top}}, inner[4] = {{left + soft, foot + soft}, {right - soft, foot + soft}, {right - soft, top - soft}, {left + soft, top - soft}};
        for (size_t i = 0; i < 4; i++) {
            const size_t next = (i + 1) % 4;
            add({node(outer[i], 0, 0.45), node(outer[next], 0, 0.45), node(inner[next], out, 1), node(inner[i], out, 1)}, side);
        }
        add({node(inner[0], out, 1), node(inner[1], out, 1), node(inner[2], out, 1), node(inner[3], out, 1)}, front);
    }
    // A hole with steep sides, so deep that it is black in there
    void add_hole(double left, double foot, double right, double top, double soft, double deep, int side) const {
        constexpr double kAtEdge = 0.7, kGround = 0.05;
        const Dot outer[4] = {{left, foot}, {right, foot}, {right, top}, {left, top}}, inner[4] = {{left + soft, foot + soft}, {right - soft, foot + soft}, {right - soft, top - soft}, {left + soft, top - soft}};
        add({node(inner[0], -deep, kGround), node(inner[1], -deep, kGround), node(inner[2], -deep, kGround), node(inner[3], -deep, kGround)}, side);
        for (size_t i = 0; i < 4; i++) {
            const size_t next = (i + 1) % 4;
            add({node(outer[i], 0, kAtEdge), node(outer[next], 0, kAtEdge), node(inner[next], -deep, kGround), node(inner[i], -deep, kGround)}, side);
        }
    }

private:
    const Run& run_;
    const WallCourse& course_;
    const Place& place_;
    const double lit_, high_;
    std::vector<Corner>& corners_;
    const double wide_ = place_.to - place_.from, slope_ = std::hypot(run_.lean, run_.high);
    const double ahead_ = run_.high / slope_, raised_ = run_.lean / slope_;  // the way out of a wall that leans back
    Stone::Colour tones_[kTones];
};

void WallCourses::add_eyed(const Run& run, const WallCourse& course, const Place& place, double lit, std::vector<Corner>& corners) const {
    constexpr double kHigh = 7;
    const Carver on(*this, run, course, place, lit, kHigh, corners);
    // The ground, which lies in the shade of the edge above. The eye, its frame and the wall are of one stone, so it is this shade that lets one read them.
    // It lies around two holes and comes after them, or one would see more of these than their mouths. An eye
    // that goes around would see through a gap between it and the ledge below.
    constexpr double kLow = 0.42, kDeep = 0.16, kSill = 2.6, kTop = 5.4, kInner = 3.5, kOuter = 5.5, kSide = kWide / 2;
    const auto ground = [&](double left, double low, double right, double high) {
        const auto lit_at = [](double up) { return kLow + (kDeep - kLow) * up / kHigh; };
        on.add({on.node({left, low}, 0, lit_at(low)), on.node({right, low}, 0, lit_at(low)), on.node({right, high}, 0, lit_at(high)), on.node({left, high}, 0, lit_at(high))}, 1);
    };
    for (const double left : {-kOuter, kInner}) on.add_hole(left, kSill, left + kOuter - kInner, kTop, 0.3, 0.9, 1);
    ground(-kSide, run.around ? -1.5 : 0, kSide, kSill);
    ground(-kSide, kSill, -kOuter, kTop);
    ground(-kInner, kSill, kInner, kTop);
    ground(kOuter, kSill, kSide, kTop);
    ground(-kSide, kTop, kSide, kHigh);
    on.add_slab(-4.4, 0, 4.4, 1.1, 0.25, 0.9, 1, 2);
    for (const double side : {-1.0, 1.0}) on.add_slab(side * 6.85 - 1.05, 0.1, side * 6.85 + 1.05, kHigh, 0.45, 1.5, 1, 3);
    // Some of the eyes have lost a piece.
    const int lost = chance(place.number, place.seed, 62) < course.cut.broken ? static_cast<int>(chance(place.number, place.seed, 63) * 3.99) : -1;
    const Dot middle{0, 4};
    const Ring foot = ring(middle, 3.2, 2.75, 1.0, 0, 0.3), outer = ring(middle, 2.75, 2.35, 0.9, 1.6, 1), inner = ring(middle, 1.6, 1.3, 0.35, 1.6, 1), bottom = ring(middle, 1.25, 1.0, 0.2, 0.2, 0.12);
    on.add_sides(foot, outer, 2, lost);
    on.add_front(bottom, 1);
    on.add_sides(bottom, inner, 1, lost);
    on.add_sides(inner, outer, 3, lost);
}

// A block in a house, as the game draws it: its lower corners are round, a pale edge runs down either side, and in its middle there is a ring. All of it is one stone and lies close to
// the wall, so there is no hole in it. The only shade on it is that of the slabs above.
void WallCourses::add_ringed(const Run& run, const WallCourse& course, const Place& place, double lit, std::vector<Corner>& corners) const {
    constexpr double kHigh = 8, kSide = kWide / 2, kHalf = 7.35, kLowest = 0.45, kRound = 1.8, kSoft = 0.45, kOut = 0.9, kShade = 5.4, kOpen = 0.92, kShaded = 0.38, kGap = 0.30, kBelow = 0.45;
    const Carver on(*this, run, course, place, lit, kHigh, corners);
    // What one sees between two of them, and below. An eye that goes around would see through a gap there.
    const double low = run.around ? -1.5 : 0;
    on.add({on.node({-kSide, low}, 0, kGap), on.node({kSide, low}, 0, kGap), on.node({kSide, kHigh}, 0, kGap), on.node({-kSide, kHigh}, 0, kGap)}, 0);
    // From its upper left corner around its foot to the upper right one: its outline on the wall, and its face
    const Dot outline[6] = {{-kHalf, kHigh}, {-kHalf, kLowest + kRound}, {-kHalf + kRound, kLowest}, {kHalf - kRound, kLowest}, {kHalf, kLowest + kRound}, {kHalf, kHigh}};
    const double in = kHalf - kSoft, foot = kLowest + kSoft, bends = kRound - 0.4 * kSoft;
    const Dot face[6] = {{-in, kHigh}, {-in, foot + bends}, {-in + bends, foot}, {in - bends, foot}, {in, foot + bends}, {in, kHigh}};
    for (size_t i = 0; i < 5; i++) {
        const bool is_side = i == 0 || i == 4;
        on.add({on.node(outline[i], 0, kBelow), on.node(outline[i + 1], 0, kBelow), on.node(face[i + 1], kOut, kOpen), on.node(face[i], kOut, is_side ? kShaded : kOpen)}, is_side ? 2 : 1);
    }
    const auto at = [&](const Dot& dot, double open) { return on.node(dot, kOut, open); };
    on.add({at(face[1], kOpen), at(face[2], kOpen), at(face[3], kOpen), at(face[4], kOpen)}, course.front);
    on.add({at(face[1], kOpen), at(face[4], kOpen), at({in, kShade}, kOpen), at({-in, kShade}, kOpen)}, course.front);
    on.add({at({-in, kShade}, kOpen), at({in, kShade}, kOpen), at(face[5], kShaded), at(face[0], kShaded)}, course.front);
    // Its pale edges, which get narrow where they go around its foot
    constexpr double kLine = 1.05, kStands = 1.15;
    for (const double side : {-1.0, 1.0}) {
        const Dot a{side * in, kHigh}, b{side * in, foot + bends}, c{side * (in - bends), foot}, d{side * (in - kLine), foot + bends + 0.35}, e{side * (in - kLine), kHigh};
        on.add({on.node(a, kStands, kOpen), on.node(b, kStands, kOpen), on.node(d, kStands, kOpen), on.node(e, kStands, kOpen)}, course.top);
        on.add({on.node(b, kStands, kOpen), on.node(c, kStands, kOpen), on.node(d, kStands, kOpen)}, course.top);
    }
    const Dot middle{0, 4.2};
    const Ring around = ring(middle, 2.65, 2.15, 1.0, kOut, 0.55), outer = ring(middle, 2.35, 1.90, 0.85, kOut + 0.55, 1), inner = ring(middle, 1.30, 1.05, 0.45, kOut + 0.55, 1), bottom = ring(middle, 1.10, 0.90, 0.35, kOut + 0.2, 0.92);
    constexpr int kWhole = -1;
    on.add_sides(around, outer, 1, kWhole);
    on.add_front(bottom, 1);
    on.add_sides(bottom, inner, 1, kWhole);
    on.add_sides(inner, outer, course.top, kWhole);
}

// A large broken rock. Its top is as grey and as level as that of the wall and has three corners, one of which hangs over the room, and its worn edges catch the light. From that one
// a ridge runs down to its foot, where it is narrow. In the drawing light comes from the left, so what falls back on the right of it is dark, down to the next rock.
void WallCourses::add_peaked(const Run& run, const WallCourse& course, const Place& place, double lit, std::vector<Corner>& corners) const {
    constexpr double kAhead = 7.4, kOnLow = 9.4, kHalf = 4.6, kBegins = 0.2, kOver = 1.4, kTip = 0.5, kWorn = 0.7, kLift = 0.35, kBeside = 7.9, kBehind = 0.3, kSunk = 1.6, kDark = 0.30, kFlat = 0.52;
    const Carver on(*this, run, course, place, lit, 1, corners);
    double any[10];  // from -1 to 1
    for (int i = 0; i < 10; i++) any[i] = chance(place.number, place.seed, 64 + i) * 2 - 1;
    const bool low = run.part == WallPart::kLow;
    const double foot = run.high * run.risen(course.low), high = run.high, tall = high - foot;
    const double point = 0.4 + 1.4 * any[0], out = (low ? kOnLow : kAhead) + 0.8 * any[1], left = -kHalf + 0.8 * any[2], right = kHalf + 0.8 * any[3];
    // So far the wall itself is behind its foot at a height.
    const auto slope = [&](double z) { return run.lean * z / high; };
    const auto spot = [&](double x, double z, double before, double open, double up) { return on.at(x, slope(z) - before, z, open, up); };
    const Node tip = on.at(point, run.lean - out, high + kTip, 1, 0.5), a = on.at(left, run.lean - kBegins, high + kOver, 1, 0.5), b = on.at(right, run.lean - kBegins, high + kOver, 1, 0.5);
    // What lies between it and the next one, up there and halfway down
    const Node west = on.at(-kBeside, run.lean - kBehind, high - kSunk, 0.52, 0.45), east = on.at(kBeside, run.lean - kBehind, high - kSunk, 0.16, 0.45);
    const auto with = [](Node node, double open) { return node.open = open, node; };
    if (low) {
        const Node before = on.at(-5.4 + 0.8 * any[4], run.lean - out * 0.8, high - 2.6, 0.46, 0.3), beyond = on.at(5.6 + 0.8 * any[5], run.lean - out * 0.8, high - 2.6, 0.18, 0.3);
        on.add({west, before, tip, a}, course.front);
        on.add({beyond, east, with(b, kDark), with(tip, kDark)}, course.front);
    } else {
        const double half = foot + (0.50 + 0.06 * any[4]) * tall;
        const Node bend = spot(point * 0.6 + 1.0 * any[5], half, 4.4 + 0.7 * any[6], 0.86, 0.3), end = spot(-0.4 + 1.2 * any[7], foot + 1, 2.2, 0.55, 0.1);
        const Node aside = spot(-7.6 + 0.5 * any[8], half + 0.04 * tall, 0.9, 0.62, 0.3), astray = spot(7.4 + 0.5 * any[9], half - 0.02 * tall, 0.7, 0.20, 0.3);
        const Node lower = spot(-5.2 + 0.8 * any[4], foot + 0.12 * tall, 0.5, 0.40, 0.1), other = spot(4.6 + 0.8 * any[6], foot + 0.08 * tall, 0.4, 0.14, 0.1);
        on.add({lower, end, bend, aside}, course.front);
        on.add({with(end, kDark), other, astray, with(bend, kDark)}, course.front);
        on.add({aside, bend, tip, west}, course.front);
        on.add({with(bend, kDark), astray, east, with(tip, kDark)}, course.front);
        on.add({west, tip, a}, course.front);
        on.add({with(tip, kDark), east, with(b, kDark)}, course.front);
    }
    const Node inner = on.at(point, run.lean - out + kWorn * 1.8, high + kTip + kLift, 1, 0.64),
               c = on.at(left + 1.6 * kWorn, run.lean - kBegins, high + kOver + kLift, 1, 0.72), d = on.at(right - kWorn, run.lean - kBegins, high + kOver + kLift, 1, 0.72);
    on.add({a, tip, inner, c}, course.top);
    on.add({tip, b, d, inner}, course.top);
    on.add({with(c, kFlat), with(inner, kFlat), with(d, kFlat)}, course.top);
}

// Their tops go on over the edge of the wall's, each a different way. No mason has been in that tower, and a straight line over its rocks would be a parapet.
void WallCourses::add_heads(const Run& run, const WallCourse& course, int number, double from, double to, std::vector<Corner>& corners) const {
    constexpr double kLeast = 2.2, kMore = 3.2, kHalf = 4.6, kBegins = 0.2, kHigh = 1.75, kLies = 1.3;
    // They come with the tops, whose picture has no pixel of the wall, and are as light as those: what is darker there would be a hole behind each of them.
    const Stone::Colour colour = on_top_of(WallStones::kOfTops);
    const double in_stone = light_in_stone(grid_.wall_kind), flat = in_stone_ ? in_stone : 0.80, back = in_stone_ ? in_stone : 0.92, lies = in_stone_ ? kOnEdge : 0.72;
    Joints joints = joints_of(run, course, number);
    lay_by_hand(run, course, joints);
    for (int stone = 0; stone < joints.count; stone++) {
        const Place place{stone, joints.seed, joints.at(stone) + joints.half(stone), joints.at(stone + 1) - joints.half(stone + 1), stone == 0, stone + 1 == joints.count, 0, 0, 0, 1, {}};
        const double middle = (place.from + place.to) / 2;
        if (middle < from || middle >= to || !stands_plain(run, course, place)) continue;
        const Carver on(*this, run, course, place, lit(course, place), 1, corners);
        const auto any = [&](int which) { return chance(place.number, place.seed, which); };
        const double left = -kHalf + 0.8 * (2 * any(66) - 1) + 1.1, right = kHalf + 0.8 * (2 * any(67) - 1) - 0.7;  // as the rock below it (add_peaked)
        const auto spot = [&](double x, double behind, double high, double open) { return on.at(x, run.lean + behind, run.high + high, open, lies); };
        const double deep = kLeast + kMore * any(76), other = kLeast + kMore * any(77);
        on.add({spot(left, -kBegins, kHigh, flat), spot(right, -kBegins, kHigh, flat), spot(right - 0.6 - 2.2 * any(78), other, kLies, back), spot(left + 0.6 + 2.2 * any(79), deep, kLies, back)}, colour);
    }
}

}  // namespace beyond
