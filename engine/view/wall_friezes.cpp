// Crowns that are carved out of flat faces, so that they are there in every quality. The sewers and the ruins have blocks between two raised
// edges, each with a square eye and a boss on either side of it, and Moldorm's tower large rocks that get narrow towards their lower ends.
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
        for (int tone = 0; tone < kTones; tone++) tones_[tone] = walls.colour_of(run, place.from + wide_ / 2, tone);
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
    // A place on the wall's top, so high over it: at its front edge (0), at the pale one around the room (1), or between them.
    Node above(double along, double part, double over, double open) const {
        const double front = run_.lean - course_.out, other = run_.other - course_.out, far = run_.far - kPaleEdge;
        Node made;
        made.back = front + (far - front) * part;
        made.z = run_.high + over;
        // It does not reach over the top of a wall that it meets.
        const double across = other + (far - other) * part;
        made.along = std::clamp(place_.from + wide_ * (along / kWide + 0.5), run_.begins(across, made.z), run_.ends(across, made.z));
        made.open = open;
        // No joint is on it (stone_shaders.h).
        made.across = 0.5 + 0.5 * along / kWide;
        made.up = 0.64 + 0.18 * part;
        return made;
    }
    // A flat one, in a tone of the wall. Three corners make a triangle.
    void add(std::initializer_list<Node> nodes, int tone) const { add(nodes, tones_[tone], lit_); }
    // `leans`: it has light as if it leaned so far towards the room.
    void add(std::initializer_list<Node> nodes, const Stone::Colour& colour, double lit, double leans = 0) const {
        constexpr double kHidden = -0.3, kFlat = 1e-6;  // what looks away from us so far is never seen
        std::array<Node, 4> around;
        for (size_t i = 0; i < 4; i++) around[i] = nodes.begin()[std::min(i, nodes.size() - 1)];
        const auto spot = [](const Node& at) { return Vector{at.along, -at.back, at.z}; };
        Vector faces = unit(cross(spot(around[2]) - spot(around[0]), spot(around[3]) - spot(around[1])));
        const double outwards = faces.y * ahead_ + faces.z * raised_;
        if (outwards < -kFlat || (outwards < kFlat && faces.z < 0)) faces = faces * -1.0;  // one straight out of the wall looks up
        const double south = run_.way == kSouth ? faces.y : run_.way == kNorth ? -faces.y : faces.x;
        if (south * 0.56 + faces.z * 0.83 < kHidden) return;
        if (leans > 0) faces = unit(faces + Vector{0, leans, 0});
        for (Node& at : around) {
            at.normal = faces;
            corners_.push_back(corner(run_, colour, lit, at, true));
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
    // The ground, which lies in the shade of the edge above
    on.add({on.node({-kWide / 2, 0}, 0, 0.7), on.node({kWide / 2, 0}, 0, 0.7), on.node({kWide / 2, kHigh}, 0, 0.25), on.node({-kWide / 2, kHigh}, 0, 0.25)}, 1);
    on.add_slab(-4.4, 0, 4.4, 1.1, 0.25, 0.9, 1, 2);
    for (const double side : {-1.0, 1.0}) {
        on.add_slab(side * 4.7 - 0.95, 2.7, side * 4.7 + 0.95, 5.3, 0.4, 0.9, 1, 2);
        on.add_slab(side * 6.85 - 1.05, 0.1, side * 6.85 + 1.05, kHigh, 0.45, 1.5, 1, 3);
    }
    // Some of the eyes have lost a piece.
    const int lost = chance(place.number, place.seed, 62) < course.cut.broken ? static_cast<int>(chance(place.number, place.seed, 63) * 3.99) : -1;
    const Dot middle{0, 4};
    const Ring foot = ring(middle, 3.2, 2.75, 1.0, 0, 0.5), outer = ring(middle, 2.75, 2.35, 0.9, 1.6, 1), inner = ring(middle, 1.6, 1.3, 0.35, 1.6, 1), bottom = ring(middle, 1.25, 1.0, 0.2, 0.2, 0.4);
    on.add_sides(foot, outer, 2, lost);
    on.add_front(bottom, 1);
    on.add_sides(bottom, inner, 1, lost);
    on.add_sides(inner, outer, 3, lost);
}

// What tells one large rock from the next. Its upper face begins at the outer edge of the wall's top and has its point over the room.
struct WallCourses::Prow {
    Prow(const Run& run, const Place& place) : deep(run.far - kPaleEdge - run.lean) {
        for (int i = 0; i < 8; i++) any[i] = chance(place.number, place.seed, 64 + i) * 2 - 1;
        left = -6.6 + any[0];
        right = 6.8 + any[1];
        point = 0.6 + 1.4 * any[2];
        out = 4.2 + 0.7 * any[3];
    }
    double any[8];             // from -1 to 1
    double deep;               // from one edge of the wall's top to the other
    double left, right;        // the ends of that face, from the middle of its place
    double point, out;         // where its point is, and how far that lies before the wall
    double inside(double end) const { return end + (point - end) * deep / (deep + out); }  // where its edge comes to that of the wall
};

// From there the rock gets narrow down to its foot. A low wall has hardly any top, so all of the face leans towards us.
void WallCourses::add_peaked(const Run& run, const WallCourse& course, const Place& place, double lit, std::vector<Corner>& corners) const {
    constexpr double kHigh = 14, kPale = 1.1;
    const Carver on(*this, run, course, place, lit, kHigh, corners);
    const Prow is(run, place);
    const Dot left{-7.8, kHigh}, right{7.8, kHigh}, foot{-2.7 + 0.8 * is.any[4], 0.8 + 0.8 * is.any[5]}, other{2.6 + 0.8 * is.any[6], 0.4 + 0.6 * is.any[7]};
    const Node top_left = on.node(left, 0, 0.7), top_right = on.node(right, 0, 0.7), first = on.node(foot, 1.6, 0.6), second = on.node(other, 1.6, 0.6);
    const Node behind = on.node(foot, -0.4, 0.3), beside = on.node(other, -0.4, 0.3);
    on.add({behind, beside, second, first}, 0);
    if (run.part != WallPart::kLow && run.far > 0) {
        const Node bent = on.node({is.point * 0.6 + 0.9 * is.any[0], 6.6 + 1.1 * is.any[1]}, is.out * 0.86, 0.85), point = on.node({is.point, kHigh}, is.out, 1);
        const Node aside = on.node({-6.6 + 0.7 * is.any[6], 5.8 + is.any[5]}, 0.4, 0.55), astray = on.node({6.4 + 0.7 * is.any[4], 5.4 + is.any[7]}, 0.4, 0.45);
        on.add({aside, behind, first, bent}, 1);
        on.add({beside, astray, bent, second}, 0);
        on.add({first, second, bent}, 2);
        on.add({top_left, aside, bent, point}, 2);
        on.add({astray, top_right, point, bent}, 1);
        // Its shoulders, and the point of the face between them
        const double from = is.inside(is.left), to = is.inside(is.right);
        const Node a = on.node({from, kHigh}, 0, 1), b = on.node({to, kHigh}, 0, 1), c = on.node({from + kPale, kHigh}, 0, 1), d = on.node({to - kPale, kHigh}, 0, 1);
        const Node e = on.node({is.point, kHigh}, is.out - kPale * 2, 1);
        on.add({top_left, point, a}, 1);
        on.add({b, point, top_right}, 1);
        on.add({a, point, e, c}, 4);
        on.add({point, b, d, e}, 4);
        on.add({c, e, d}, 3);
        return;
    }
    const Dot from{-4.6 + is.any[0], kHigh}, to{4.8 + is.any[1], kHigh}, peak{is.point, 7.2 + 1.2 * is.any[4]};
    const double out = is.out + 0.8;
    const Node peaked = on.node(peak, out, 1);
    on.add({top_left, behind, first, peaked}, 2);
    on.add({top_left, peaked, on.node(from, 1.2, 0.8)}, 2);
    on.add({beside, top_right, peaked, second}, 1);
    on.add({top_right, on.node(to, 1.2, 0.8), peaked}, 1);
    on.add({first, second, peaked}, 2);
    // It has a worn edge, which is the lightest of all.
    const Dot inner_from{from.x + kPale * 1.5, kHigh - kPale}, inner_to{to.x - kPale * 1.5, kHigh - kPale}, inner_peak{peak.x, peak.y + kPale * 1.6};
    const Node a = on.node(from, 1.2, 0.8), b = on.node(to, 1.2, 0.8), c = on.node(inner_from, 1.7, 0.9), d = on.node(inner_to, 1.7, 0.9), e = on.node(inner_peak, out - 0.7, 1);
    on.add({a, peaked, e, c}, 4);
    on.add({peaked, b, d, e}, 4);
    on.add({c, d, e}, 3);
}

// The upper faces of those rocks, one beside the other all around the room, with worn edges that are the lightest of all.
void WallCourses::add_crests(const Run& run, double from, double to, std::vector<Corner>& corners) const {
    constexpr double kThick = 1.7, kBevel = 0.7, kPale = 1.5, kBeside = 5, kPaleLit = 1.0, kLit = 0.85, kSide = 0.8, kLip = 0.7, kLow = 0.3, kLeans = 0.8;
    const WallStyle style = wall_style(grid_.wall_kind, run.part);
    const int number = style.count - 2;
    if (number < 0 || run.far <= 0 || run.part == WallPart::kLow || style.courses[number].cut.shape != StoneCut::kPeaked) return;
    const WallCourse& course = style.courses[number];
    const Joints joints = joints_of(run, course, number);
    const double grid_from = run.way == kEast || run.way == kWest ? grid_.y : grid_.x;
    const auto is_bare = [&](double along) { return is_plain(run, static_cast<int>(std::floor((along - grid_from) / kTile))); };
    const Stone::Colour side = on_top_of(WallStones::kOfTops), pale = on_top_of(WallStones::kOfEdges), face = on_top_of(WallStones::kOfCrests);
    for (int stone = 0; stone < joints.count; stone++) {
        const Place place{stone, joints.seed, joints.at(stone), joints.at(stone + 1), stone == 0, stone + 1 == joints.count, 0, 0};
        const double middle = (place.from + place.to) / 2;
        if (middle < from || middle >= to || !is_bare(middle - kBeside) || !is_bare(middle + kBeside)) continue;
        const Carver on(*this, run, course, place, 1, 1, corners);
        const Prow is(run, place);
        // Its face goes from the outer edge to that over the room, and a little down there, where its point goes on (add_peaked).
        const double left = is.inside(is.left), right = is.inside(is.right), inner = 1 - kPale / is.deep;
        const Node outer[] = {on.above(is.left, 1, kThick, kPaleLit), on.above(left, 0, kThick, kPaleLit), on.above(left, -kLip / is.deep, kLow, kPaleLit),
                              on.above(right, -kLip / is.deep, kLow, kPaleLit), on.above(right, 0, kThick, kPaleLit), on.above(is.right, 1, kThick, kPaleLit)};
        const Node within[] = {on.above(is.left + kPale * 1.6, inner, kThick, kLit), on.above(left + kPale, 0, kThick, kLit), on.above(left + kPale, -kLip / is.deep, kLow, kLit),
                               on.above(right - kPale, -kLip / is.deep, kLow, kLit), on.above(right - kPale, 0, kThick, kLit), on.above(is.right - kPale * 1.6, inner, kThick, kLit)};
        on.add({on.above(is.left - kBevel, 1, 0, 0.3), on.above(left - kBevel, 0, 0, 0.6), outer[1], outer[0]}, side, kSide);
        on.add({on.above(right + kBevel, 0, 0, 0.6), on.above(is.right + kBevel, 1, 0, 0.3), outer[5], outer[4]}, side, kSide);
        // It lies on the level, but shines like that of a rock which falls towards the room.
        on.add({within[0], within[1], within[4], within[5]}, face, kOnEdge, kLeans);
        on.add({within[1], within[2], within[3], within[4]}, face, kOnEdge, kLeans);
        for (const int at : {0, 1, 3, 4, 5}) on.add({outer[at], outer[(at + 1) % 6], within[(at + 1) % 6], within[at]}, pale, kOnEdge, kLeans);
    }
}

}  // namespace beyond
