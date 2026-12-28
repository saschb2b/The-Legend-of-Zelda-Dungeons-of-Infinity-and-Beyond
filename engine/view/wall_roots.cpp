#include "view/wall_roots.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/root_net.h"
#include "view/solids.h"
#include "view/wood_grain.h"

namespace beyond {

namespace {

constexpr int kBends = 10, kNone = RootNet::kNone;
constexpr double kWide = 32, kHalf = 16, kPi = 3.14159265358979;

// One root of a curtain. Its places are pixels of the game's picture: along the wall, down it and out of it.
struct Strand {
    double stump;    // how far down it is left once it is cut. 0 for one that grows out of another
    int from, into;  // the numbers of those that it grows out of and into
    int bends;
    RootBend at[kBends];
};

// As in the game's drawing two mats hang beside each other, and this is one of them. Three stems come out below the crown of the wall. The left one bulges and winds
// down to the floor, the right one bends in, and where it meets the one that comes from the left, they are one. Below that crossing it is a net of short loops, and
// the wall shines through two of its holes. Those that lie over others come later, and first of all the hairs.
constexpr int kHairs = 6;  // so many are too thin for the lighter qualities
enum Named { kLeftHair, kInLeftHole, kBelowLoop, kRightHair, kLowHair, kRing, kRim, kMiddle, kRightStem, kLink, kLoop, kLeftStem, kCrossing, kInBundle };
constexpr Strand kBundle[] = {
    {0, kLeftStem, kNone, 3, {{1.9, 14, 0.4, 0.55}, {0.3, 15.9, 0.5, 0.5}, {-0.1, 18.4, 0.1, 0.16}}},
    {0, kMiddle, kNone, 4, {{7.2, 7.6, 0.4, 0.5}, {5.9, 9.4, 0.5, 0.5}, {5.6, 11.6, 0.45, 0.45}, {6, 14, 0.1, 0.16}}},
    {0, kLoop, kNone, 3, {{8.2, 29.2, 0.4, 0.5}, {8.6, 31, 0.45, 0.45}, {8, 32.6, 0.1, 0.16}}},
    {0, kRightStem, kNone, 3, {{14.4, 9.4, 0.4, 0.55}, {15.9, 11.4, 0.5, 0.5}, {16.1, 14.2, 0.1, 0.16}}},
    {0, kCrossing, kNone, 4, {{12.8, 25.3, 0.4, 0.6}, {15.6, 26.6, 0.5, 0.6}, {16.1, 28.9, 0.45, 0.5}, {15.8, 31.9, 0.1, 0.16}}},
    {0, kLeftStem, kLeftStem, 5, {{2.7, 19.2, 0.55, 0.75}, {1.1, 20.4, 0.7, 0.75}, {0.45, 23, 0.75, 0.75}, {1, 25.6, 0.7, 0.75}, {2.6, 26.6, 0.55, 0.75}}},
    {0, kLeftStem, kCrossing, 3, {{3.5, 21.6, 0.6, 0.85}, {6.9, 22.4, 0.85, 0.9}, {10, 21.4, 0.6, 0.85}}},
    {7, kNone, kCrossing, 8, {{8.1, 0.4, 1.1, 1.65}, {8, 5.6, 1.35, 1.8}, {8.3, 10.6, 1.4, 1.75}, {9.6, 13.9, 1.3, 1.5}, {12.1, 16.3, 1.1, 1.4}, {14.1, 18.8, 1.3, 1.45}, {14.2, 21.8, 1.2, 1.4}, {12.6, 25.2, 0.7, 1.1}}},
    {7, kNone, kCrossing, 7, {{11.9, -1, 1.35, 1.5}, {12.3, 5, 1.45, 1.55}, {13.3, 10, 1.5, 1.6}, {14.1, 13.4, 1.55, 1.55}, {13.2, 15.9, 1.55, 1.5}, {11.2, 17.4, 1.45, 1.4}, {8.9, 18.8, 0.8, 1.25}}},
    {0, kLeftStem, kCrossing, 3, {{3.3, 21.6, 0.65, 0.95}, {5.8, 20, 0.9, 0.95}, {8.4, 18.3, 0.6, 0.9}}},
    {0, kLeftStem, kCrossing, 7, {{3.9, 23.4, 0.7, 1.2}, {4.9, 25.8, 1.1, 1.3}, {6, 28, 1.15, 1.3}, {7.9, 29.1, 1.2, 1.3}, {9.6, 27.9, 1.15, 1.3}, {10.2, 25.6, 1.1, 1.25}, {10.6, 21.8, 0.6, 1.15}}},
    {8, kNone, kNone, 10, {{4.4, -1, 1.35, 1.6}, {3.7, 6, 1.45, 1.65}, {2.8, 11.5, 1.55, 1.7}, {2.1, 16.4, 1.45, 1.65}, {2.6, 20, 1.55, 1.7}, {4, 22.4, 1.55, 1.65}, {3.3, 25.2, 1.4, 1.6}, {2.1, 27.9, 1.25, 1.45}, {2.5, 30.3, 0.9, 1.2}, {4, 32, 0.2, 0.65}}},
    {0, kLeftStem, kNone, 9, {{2.4, 12.6, 0.75, 1.15}, {4.8, 15.4, 1.7, 1.5}, {7.1, 17.8, 2.1, 1.6}, {9.3, 19.9, 2.4, 1.8}, {10.4, 22.2, 2.15, 1.65}, {12.2, 24.5, 2, 1.6}, {13.7, 27, 1.7, 1.5}, {13.9, 29.6, 1.15, 1.3}, {12.8, 32, 0.2, 0.65}}},
};
static_assert(std::size(kBundle) == kInBundle);
constexpr int kHanging = 2 * kInBundle;

// What lies at the foot of the wall once they are cut, as in the drawing a thick mat with both of its ends turned up: two rows, one curl at each side that goes on
// below those as the third row, three across all of them, and first of all the hairs again. Most of their ends are below others.
constexpr int kHeapHairs = 8;
enum Lying { kHairLeft, kHairUp, kHairLow, kHairRight, kHairEnd, kHairBack, kHairFront, kHairFoot, kRowLeft, kRowRight, kAcrossLeft, kCurlLeft, kAcrossMiddle, kAcrossRight, kCurlRight, kInHeap };
constexpr Strand kFallen[] = {
    {0, kNone, kNone, 4, {{4.7, 25.4, 0.4, 0.45}, {5.6, 23.2, 0.6, 0.55}, {5.1, 21.6, 0.4, 0.5}, {6.2, 20.2, 0.1, 0.3}}},
    {0, kNone, kNone, 4, {{14.2, 25.4, 0.4, 0.45}, {15.4, 23, 0.6, 0.55}, {17.6, 22.1, 0.5, 0.5}, {18, 20.6, 0.1, 0.35}}},
    {0, kCurlLeft, kNone, 4, {{2.2, 28.6, 0.4, 0.5}, {1, 29.9, 0.5, 0.5}, {0.4, 31.2, 0.4, 0.45}, {-0.9, 31.8, 0.1, 0.3}}},
    {0, kNone, kNone, 4, {{24.4, 25.2, 0.4, 0.45}, {24.8, 23.2, 0.6, 0.5}, {23.6, 21.9, 0.5, 0.5}, {24.4, 20.6, 0.1, 0.35}}},
    {0, kCurlRight, kNone, 4, {{29.6, 28.4, 0.4, 0.5}, {31.1, 29.5, 0.5, 0.5}, {31.4, 31, 0.4, 0.45}, {32.6, 32, 0.1, 0.3}}},
    {0, kNone, kNone, 4, {{10.4, 25.2, 0.4, 0.45}, {9.7, 23, 0.6, 0.5}, {10.9, 21.6, 0.5, 0.5}, {10.3, 19.9, 0.1, 0.3}}},
    {0, kNone, kNone, 4, {{12.4, 30.6, 0.5, 0.45}, {13.2, 31.9, 0.7, 0.5}, {12.6, 32.9, 0.5, 0.45}, {13.7, 33.7, 0.1, 0.3}}},
    {0, kNone, kNone, 4, {{19.8, 30.8, 0.5, 0.45}, {20.4, 32.2, 0.7, 0.5}, {21.9, 32.6, 0.5, 0.45}, {22.6, 33.8, 0.1, 0.3}}},
    {0, kCurlLeft, kCurlRight, 5, {{2.5, 24.4, 0.6, 1}, {8.6, 23.6, 1.5, 1.15}, {15.6, 24, 1.5, 1.15}, {22.3, 23.3, 1.4, 1.15}, {29.4, 24.1, 0.6, 1}}},
    {0, kCurlLeft, kCurlRight, 5, {{2.4, 27, 0.7, 1.05}, {8.8, 26.9, 1.7, 1.2}, {15.8, 27.5, 1.8, 1.2}, {22.8, 26.8, 1.8, 1.15}, {29.9, 26.8, 0.7, 1}}},
    {0, kNone, kNone, 5, {{6.4, 22.1, 0.3, 0.8}, {8.8, 24.2, 2.4, 1.25}, {11, 26.8, 2.8, 1.35}, {10.8, 29.8, 2.7, 1.2}, {9.6, 32.4, 0.3, 0.85}}},
    {0, kNone, kAcrossMiddle, 7, {{4.4, 20.7, 0.3, 0.8}, {1.8, 22.6, 1.8, 1.25}, {1.1, 25.8, 2.2, 1.6}, {2.8, 29.2, 2.2, 1.5}, {7, 30.8, 1.8, 1.35}, {12, 30.7, 1.6, 1.3}, {16.2, 31.2, 0.8, 0.95}}},
    {0, kNone, kNone, 5, {{21.6, 22, 0.3, 0.95}, {19.7, 24.4, 2.4, 1.2}, {17, 27.1, 2.7, 1.35}, {15.6, 29.4, 2.7, 1.25}, {16.3, 32.3, 0.4, 0.85}}},
    {0, kNone, kNone, 5, {{26.8, 22.3, 0.3, 0.9}, {25.9, 24.8, 2.4, 1.15}, {23.6, 27.2, 2.6, 1.25}, {23, 29.8, 2.6, 1.2}, {23.8, 32.3, 0.3, 0.75}}},
    {0, kNone, kAcrossMiddle, 7, {{28.8, 21, 0.3, 0.8}, {30.8, 23.2, 1.8, 1.35}, {31.2, 26.4, 2.2, 1.45}, {29.8, 29.4, 2.1, 1.45}, {25.8, 31, 1.8, 1.3}, {20.4, 30.8, 1.6, 1.25}, {15.8, 31, 0.7, 0.95}}},
};
static_assert(std::size(kFallen) == kInHeap);
// Which of these each of those that hang becomes. Some end below the others, where nobody sees them.
constexpr struct {
    Lying strand;
    bool is_seen;
} kHeap[][2] = {{{kHairLeft, true}, {kHairUp, true}},     {{kHairLow, true}, {kHairEnd, true}},    {{kHairFront, true}, {kHairRight, true}},  {{kHairBack, true}, {kHairFoot, true}}, {{kAcrossLeft, false}, {kAcrossMiddle, false}},
               {{kCurlLeft, false}, {kAcrossRight, false}}, {{kAcrossLeft, false}, {kAcrossMiddle, false}}, {{kRowLeft, true}, {kRowRight, true}},    {{kAcrossLeft, true}, {kAcrossMiddle, true}},    {{kAcrossLeft, false}, {kAcrossMiddle, false}},
               {{kAcrossRight, false}, {kCurlRight, false}}, {{kCurlLeft, true}, {kAcrossRight, true}}, {{kAcrossLeft, false}, {kCurlRight, true}}};
static_assert(std::size(kHeap) == kInBundle);

// How much light they keep from the wall behind one mat, in rows down it. Beside it there is none of that. Between two of these places it changes evenly, so nothing of
// it has an edge, and in two of the holes that wall shines through.
constexpr double kPlaces[] = {-2.2, 0.4, 4.6, 7.8, 11.2, 15.6, 18.2};
constexpr size_t kInside = std::size(kPlaces) - 2;
struct Dark {
    double down, much[kInside];
};
constexpr Dark kBehind[] = {{-1, {0.3, 0.9, 0.9, 0.9, 0.4}}, {5, {0.6, 0.95, 0.95, 0.95, 0.7}}, {12, {0.85, 0.97, 0.97, 0.97, 0.85}}, {19, {0.88, 0.97, 0.97, 0.97, 0.88}},
                            {23.2, {0.5, 0.97, 0.85, 0.97, 0.9}}, {25.4, {0.8, 0.97, 0.05, 0.97, 0.9}}, {30, {0.85, 0.95, 0.9, 0.95, 0.85}}, {33.6, {0, 0, 0, 0, 0}}};
constexpr Dark kBehindStumps[] = {{-1, {0.2, 0.85, 0.85, 0.85, 0.4}}, {4, {0.3, 0.8, 0.8, 0.8, 0.5}}, {9, {0, 0, 0, 0, 0}}};
constexpr Dark kBehindHeap[] = {{21, {0, 0, 0, 0, 0}}, {25, {0.85, 0.9, 0.85, 0.9, 0.85}}, {29.5, {0.85, 0.9, 0.9, 0.9, 0.85}}, {33, {0, 0, 0, 0, 0}}};

double softly(double part) { return part * part * (3 - 2 * part); }
double mix(double one, double other, double part) { return one + part * (other - one); }

// One of all of those that hang. The right mat is like the left one, but no root grows twice.
Strand hanging(int number) {
    Strand to = kBundle[number % kInBundle];
    if (number < kInBundle) return to;
    const auto own = [&](int i, int which) { return chance(i, number * 4 + which, 463) - 0.5; };
    for (int i = 0; i < to.bends; i++) {
        const bool is_end = i == 0 || i == to.bends - 1;
        to.at[i].along += kHalf + (is_end ? 0 : 0.5 * own(i, 0));
        to.at[i].down += is_end ? 0 : 0.8 * own(i, 1);
        to.at[i].wide *= 1 + 0.12 * own(i, 2);
    }
    to.from += to.from == kNone ? 0 : kInBundle;
    to.into += to.into == kNone ? 0 : kInBundle;
    to.stump += to.stump > 0 ? 2.4 * own(0, 3) : 0;
    return to;
}

// The same where fire stands before it (root_fires.h). Each of the two mats goes aside as a whole.
Strand hanging(int number, const RootWay& way) {
    Strand to = hanging(number);
    const double first = number < kInBundle ? 0 : kHalf;
    for (int i = 0; i < to.bends; i++) to.at[i].along = way.along(to.at[i].along, to.at[i].down, first, first + kHalf);
    return to;
}
// And one of those that lie at the foot of the wall, for itself. Nothing is left of one that would lie in the fire.
bool lying(int number, const RootWay& way, Strand& to) {
    to = kFallen[number];
    double first = kWide, last = 0;
    for (int i = 0; i < to.bends; i++) first = std::min(first, to.at[i].along), last = std::max(last, to.at[i].along);
    if (way.is_across(first, last)) return false;
    for (int i = 0; i < to.bends; i++) to.at[i].along = way.along(to.at[i].along, to.at[i].down, first, last);
    return true;
}
bool is_hair(int number) { return number % kInBundle < kHairs; }
// Its number where the hairs are left out
int without_hairs(int number) { return number == kNone ? kNone : number - kHairs * (number / kInBundle + 1); }
int without_heap_hairs(int number) { return number == kNone ? kNone : number - kHeapHairs; }

// How far through its bends one has come down to a row
double part_at(const Strand& strand, double down) {
    double least = 0, most = strand.bends - 1;
    for (int i = 0; i < 12; i++) {
        const double middle = (least + most) / 2;
        (root_at(strand.at, strand.bends, middle).down < down ? least : most) = middle;
    }
    return least;
}

// What of it is still on the wall once it is cut
Strand stump_of(const Strand& strand) {
    constexpr int kFew = 4;
    Strand to{strand.stump, kNone, kNone, kFew, {}};
    const double till = part_at(strand, strand.stump);
    for (int i = 0; i < to.bends; i++) to.at[i] = root_at(strand.at, strand.bends, till * i / (to.bends - 1));
    return to;
}

// `is_small` for what is not all of one: it is so short that two sides are enough for it.
void add_to(RootNet& net, const Strand& strand, bool hangs, bool is_small, int number) {
    net.add(strand.at, strand.bends, {hangs && strand.from == kNone ? RootNet::kWide : RootNet::kPoint, RootNet::kPoint, strand.from, strand.into, number * 1.9, is_small});
}

enum Part { kWhole, kStumps, kOnFloor, kParts };

// How many faces they get: all of them, or in the better qualities so few that their loops are still smooth as seen from the side, or so few that they are still round,
// or so few that they hold their form as seen from the side
enum Faces { kAllOfThem, kSmooth, kRound, kFew, kLevels };

RootNet make_net(Part part, Faces faces, const RootWay& way) {
    const bool has_hairs = faces == kAllOfThem;
    RootNet net(faces <= kSmooth, faces == kRound ? 0.2 : 0.35);
    for (int i = 0; i < kHanging && part != kOnFloor; i++) {
        if (is_hair(i) && !has_hairs) continue;
        Strand strand = hanging(i, way);
        if (!has_hairs) strand.from = without_hairs(strand.from), strand.into = without_hairs(strand.into);
        if (part == kWhole) add_to(net, strand, true, !has_hairs, i);
        else if (strand.stump > 0) add_to(net, stump_of(strand), true, true, i);
    }
    for (int i = has_hairs ? 0 : kHeapHairs; i < kInHeap && part == kOnFloor; i++) {
        Strand strand;
        if (!lying(i, way, strand)) continue;
        if (!has_hairs) strand.from = without_heap_hairs(strand.from), strand.into = without_heap_hairs(strand.into);
        // Beside a fire each has gone its own way.
        if (!way.is_straight()) strand.from = strand.into = kNone;
        add_to(net, strand, false, true, i);
    }
    net.build(part != kOnFloor || way.is_straight());
    return net;
}
// They are the same in every curtain that no fire stands before.
const RootNet& net_of(Part part, Faces faces) {
    static std::unique_ptr<RootNet> known[kParts][kLevels];
    std::unique_ptr<RootNet>& net = known[part][faces];
    if (!net) net = std::make_unique<RootNet>(make_net(part, faces, {}));
    return *net;
}

constexpr double kBarkAlong = 4.5, kBarkDown = 4.5;  // the place of the picture with the middle one of the three colours of their bark. The other two are light and shade.
constexpr double kBefore = 0.1;                      // pixels from the wall to the dark
constexpr int kUpright = 128;  // a flag: its bark runs up and down, and not from west to east (body_shaders.h)

class RootPainter {
public:
    RootPainter(const WallFrame& frame, const RootLook& look, const RootWay& way, std::vector<Corner>& to) : frame_(frame), look_(look), way_(way), to_(to) {}
    void add(const RootNet& net);
    // The shade behind a mat. `much` is less than 1 while it still comes.
    template <size_t kRows>
    void add(const Dark (&dark)[kRows], bool is_right, double much = 1);
    // Whether one sees so much of them that they get all of their faces. The game looks along the walls at the sides.
    bool is_near() const { return look_.fine && sees_all(); }
    // A heap has no loops that have to be round.
    Faces faces(Part part) const { return is_near() ? kAllOfThem : look_.fine ? kSmooth : sees_all() && part == kWhole ? kRound : kFew; }

private:
    WallFrame::Place place(double along, double down, double out) const { return frame_.at(look_.turned ? kWide - along : along, down, kBefore + out * flat_ + before_); }
    void put(double along, double down, double out, const WallFrame::Place& way, double light, int matter_and_flags);
    void fold(RootNet::Face& face) const;
    bool shows() const;  // the last four corners
    bool sees_all() const { return frame_.side() == WallFrame::kNorth || AllAround::is_on(); }
    void drop() { to_.resize(to_.size() - 4); }

    const WallFrame& frame_;
    const RootLook& look_;
    const RootWay& way_;
    std::vector<Corner>& to_;
    // In a wall at a side one looks along them, and they would be over the floor. On the low one one looks down on them, and one that rises steeply would show what is below it.
    const bool is_aside_ = frame_.side() == WallFrame::kWest || frame_.side() == WallFrame::kEast;
    const double flat_ = is_aside_ ? 0.5 : frame_.side() == WallFrame::kSouth ? 0.6 : 1, before_ = look_.out * (is_aside_ ? 0.5 : 1);
};

void RootPainter::put(double along, double down, double out, const WallFrame::Place& way, double light, int matter_and_flags) {
    const WallFrame::Place there = place(along, down, out);
    const WallFrame::Shown shown = frame_.shown(kBarkAlong, kBarkDown);
    to_.push_back({static_cast<float>(there.x), static_cast<float>(there.y), static_cast<float>(there.z), body_colour(way.x, way.y, 255 * light, matter_and_flags), static_cast<float>(shown.u),
                   static_cast<float>(shown.v + Modeller::kPlain)});
}

// Of the side that looks away from the eye one sees less and less where a root bends. There it ends in a point: without it its last face would stand out like a splinter.
void RootPainter::fold(RootNet::Face& face) const {
    constexpr double kLeast = 0.45;  // pixels: less than one of a small display
    if (AllAround::is_on()) return;
    const auto seen = [](const WallFrame::Place& at) { return Dot{at.x, at.y * Modeller::kViewer.z - at.z * Modeller::kViewer.y}; };
    for (RootNet::Edge& edge : face.edges) {
        if (edge.up > 0) continue;
        const RootNet::Edge* shoulder = nullptr;  // the line next to it, at the same place on its way
        for (const RootNet::Edge& other : face.edges) {
            if (other.up > 0 && std::fabs(other.far - edge.far) < 1e-9 && (!shoulder || other.up < shoulder->up)) shoulder = &other;
        }
        if (!shoulder) continue;
        const Dot foot = seen(place(edge.along, edge.down, edge.out)), high = seen(place(shoulder->along, shoulder->down, shoulder->out));
        const Dot way = seen(frame_.way(look_.turned ? -edge.across : edge.across, edge.below, 0));
        if ((foot.x - high.x) * way.x + (foot.y - high.y) * way.y < kLeast * std::hypot(way.x, way.y)) edge = *shoulder;
    }
}

bool RootPainter::shows() const {
    const auto at = [&](size_t i) {
        const Corner& corner = to_[to_.size() - 4 + i];
        return Vector{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)};
    };
    return Modeller::shows({at(0), at(1), at(3), at(2)}, 0);
}

template <size_t kRows>
void RootPainter::add(const Dark (&dark)[kRows], bool is_right, double much) {
    for (size_t row = 0; row + 1 < kRows; row++) {
        for (size_t i = 0; i + 1 < std::size(kPlaces); i++) {
            for (size_t corner = 0; corner < 4; corner++) {
                const size_t place = i + ((corner % 2 == 1) != look_.turned);
                const Dark& at = dark[row + corner / 2];
                const double first = is_right ? kHalf : 0;
                put(way_.along(first + kPlaces[place], at.down, first, first + kHalf), at.down, 0, {}, place > 0 && place <= kInside ? much * at.much[place - 1] : 0, Matter::kShade);
            }
        }
    }
}

void RootPainter::add(const RootNet& net) {
    constexpr int kTurned[] = {0, 2, 1, 3};
    constexpr double kFromWall = 0.1, kYoung = 1.7, kLonger = 0.35;  // kYoung: so much finer is their bark than that of a trunk. What is as thin as they are has long furrows
    const auto towards = [&](double along, double down) {
        const WallFrame::Place way = frame_.way(along, down, 0);
        return dot({way.x, way.y, way.z}, Modeller::kViewer);
    };
    const double mirrored = look_.turned ? -1 : 1;
    // What is left of the light at the sides of one, and where it goes below another one. The lighter qualities have few rings, so more dark would cover all of a short one.
    const double beside = look_.fine ? 0.7 : 0.42, under = look_.fine ? 0.15 : 0.65;
    for (const int number : net.order(towards(mirrored, 0), towards(0, 1))) {
        RootNet::Face face = net.faces()[static_cast<size_t>(number)];
        fold(face);
        double across = 0, below = 0;
        for (const RootNet::Edge& edge : face.edges) across += std::fabs(edge.across), below += std::fabs(edge.below);
        const int flags = across > below ? kUpright : 0;
        WoodPlace where[4];
        for (int corner = 0; corner < 4; corner++) {
            // The other way round it is still made of the same two triangles.
            const RootNet::Edge& edge = face.edges[look_.turned ? kTurned[corner] : corner];
            // Beside another one and close to the wall there is less light.
            const double light = (beside + (1 - beside) * edge.up) * (under + (1 - under) * edge.open);
            put(edge.along, edge.down, edge.out + kFromWall / flat_, frame_.way(edge.across * mirrored * 1.2, edge.below * 1.2, 0.35 + edge.up * 0.65), light, Matter::kRoots + flags);
            where[corner] = {edge.far * kYoung * kLonger + face.root * 13, edge.around * kYoung + face.root * 5 + 8};
        }
        if (!shows()) drop();
        else if (look_.fine) WoodGrain::tell(&to_[to_.size() - 4], where, false, true);
    }
}

// --- How they fall ---------------------------------------------------------------------------------------------------

constexpr int kLoose = 7;  // bends of one that falls
// The lower part of one that has been cut in a row, so many steps ago.
Strand fallen(const Strand& strand, const Strand& heap, bool is_seen, double steps) {
    constexpr double kFast = 1.2, kFaster = 0.30, kLow = 6, kAll = 22;  // kLow: rows over which one slides that lies already
    const double drop = steps * (kFast + kFaster * steps), from = part_at(strand, strand.stump), all = std::min(drop / kAll, 1.0);
    const double wide = is_seen ? 1 : 1 - softly(std::clamp(all * 2.2 - 1.2, 0.0, 1.0));
    Strand to{0, kNone, kNone, kLoose, {}};
    for (int i = 0; i < kLoose; i++) {
        const double part = static_cast<double>(i) / (kLoose - 1);
        const RootBend hung = root_at(strand.at, strand.bends, mix(from, strand.bends - 1, part)), lies = root_at(heap.at, heap.bends, part * (heap.bends - 1));
        // Its foot is on the floor, so it gets shorter from below.
        const double way = lies.down - hung.down, share = std::min(drop / std::max(way, kLow), 1.0);
        to.at[i] = {mix(hung.along, lies.along, share * share), way > kLow ? std::min(hung.down + drop, lies.down) : mix(hung.down, lies.down, share), mix(hung.high, lies.high, share),
                    mix(hung.wide, lies.wide, all) * wide};
    }
    return to;
}

// How many steps ago the blade was at a strand. Not above 0: it is still to come.
double since_cut(const RootLook& look, const Strand& strand) {
    constexpr double kCrosses = 2.6;
    const double along = strand.at[0].along / kWide, way = look.turned == look.fall.to_right ? 1 - along : along;
    return look.fall.step + 1 - kCrosses * std::clamp(way, 0.0, 1.0);
}

// A stump, which springs up and swings the way of the blade
Strand swung(const Strand& stump, const RootLook& look, double steps) {
    constexpr double kFar = 1.5, kUp = 0.7, kQuick = 0.62, kEnds = 4.5;
    Strand to = stump;
    const double ends = std::exp(-steps / kEnds) * (1 - static_cast<double>(look.fall.step) / RootFall::kSteps), aside = kFar * std::sin(steps * kQuick) * ends;
    for (RootBend& bend : to.at) {
        const double low = std::clamp(bend.down / stump.stump, 0.0, 1.4);
        bend.along += (look.turned == look.fall.to_right ? -1 : 1) * aside * low * low;
        bend.down -= kUp * std::sin(std::min(steps * 0.5, kPi)) * low;
    }
    return to;
}

void add_falling(RootPainter& painter, const RootLook& look, const RootWay& way) {
    constexpr double kLands = 5;  // steps until the first ones lie
    RootNet net(look.fine);
    bool is_open[2] = {};
    for (int i = 0; i < kHanging; i++) {
        if (is_hair(i) && !painter.is_near()) continue;
        const Strand strand = hanging(i, way);
        const double steps = since_cut(look, strand);
        if (steps <= 0) add_to(net, strand, true, !painter.is_near(), i);
        else if (strand.stump > 0) add_to(net, swung(stump_of(strand), look, steps), true, true, i);
        is_open[i / kInBundle] |= steps > 0;
    }
    for (int i = 0; i < kHanging; i++) {
        const Strand strand = hanging(i, way);
        const double steps = since_cut(look, strand);
        if (steps <= 0 || (is_hair(i) && !painter.is_near())) continue;
        const auto& heap = kHeap[i % kInBundle][i / kInBundle];
        Strand lies;
        const bool is_left = lying(heap.strand, way, lies);
        const Strand loose = fallen(strand, is_left ? lies : strand, heap.is_seen && is_left, steps);
        if (loose.at[kLoose / 2].wide > 0.1) add_to(net, loose, false, true, heap.strand);
    }
    net.build(false);
    for (const bool right : {false, true}) {
        is_open[right] ? painter.add(kBehindStumps, right) : painter.add(kBehind, right);
        if (look.fall.step > kLands) painter.add(kBehindHeap, right, (look.fall.step - kLands) / (RootFall::kSteps - kLands));
    }
    painter.add(net);
}

}  // namespace

void add_roots(const WallFrame& frame, const RootLook& look, std::vector<Corner>& to) {
    std::vector<Corner> roots;
    const RootWay way(frame, look.fires, look.turned);
    RootPainter painter(frame, look, way, roots);
    if (look.cut && look.fall.step < RootFall::kSteps) {
        add_falling(painter, look, way);
    } else {
        for (const bool right : {false, true}) {
            look.cut ? painter.add(kBehindStumps, right) : painter.add(kBehind, right);
            if (look.cut) painter.add(kBehindHeap, right);
        }
        const auto add_part = [&](Part part) { way.is_straight() ? painter.add(net_of(part, painter.faces(part))) : painter.add(make_net(part, painter.faces(part), way)); };
        look.cut ? add_part(kStumps) : add_part(kWhole);
        if (look.cut) add_part(kOnFloor);
    }
    frame.cut(roots);
    to.insert(to.end(), roots.begin(), roots.end());
}

}  // namespace beyond
