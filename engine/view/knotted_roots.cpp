#include "view/knotted_roots.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

#include "view/chance.h"
#include "view/matter.h"
#include "view/root_net.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// One root: from the wall and back into it, or into another one.
constexpr int kMostBends = 18;
struct Knot {
    int from, into;
    int count;  // of its bends. 0 for one that is only in the other half
    RootBend bends[kMostBends];
};
constexpr int kNone = RootNet::kNone;
// In the drawing a hook comes out at the top, and below that the same root makes two rings on top of each other. Its end comes out below them once more, between its feet
// and those of a long ring with a slit in it. A short one dives below the shoulder of that. Where a root crosses itself its later part lies above, and at its end it
// grows into itself. Those that lie over others come later, and first of all some that are too thin for the lighter qualities.
//
// The drawing has all of it twice, bound into one by its dark rim. Clean rings beside each other would be numbers, 6 and 8. So one more root ties them to each other, and
// each half has its own one.
constexpr int kHairs = 4;
enum Named { kInSlit, kAtHook, kBeside, kBelow, kThickEnd, kShort, kUpper, kTie, kOverEnd, kLarge, kAll };
constexpr Knot kKnots[] = {
    {kLarge, kLarge, 3, {{2.2, 15.8, 0.4, 0.5}, {4.5, 14.8, 0.6, 0.5}, {6.9, 14.4, 0.4, 0.5}}},
    {kUpper, kNone, 4, {{7.4, 2.2, 0.4, 0.55}, {5.6, 5.4, 0.5, 0.5}, {6.1, 7.6, 0.4, 0.45}, {5.4, 9.2, 0.1, 0.3}}},
    {kUpper, kNone, 3, {{13.2, 13.6, 0.4, 0.55}, {14.7, 15.6, 0.5, 0.5}, {14.6, 18, 0.1, 0.3}}},
    {kLarge, kNone, 3, {{5.6, 19.4, 0.4, 0.55}, {7.3, 21, 0.5, 0.5}, {7.7, 22.8, 0.1, 0.3}}},
    {kUpper, kNone, 5, {{11.7, 14.4, 1, 1.5}, {11.1, 16.6, 1.5, 1.7}, {10.8, 19.2, 1.9, 2.1}, {10.5, 21.7, 1.7, 2.05}, {10.3, 23.8, 0.1, 1.2}}},
    {kNone, kLarge, 5, {{0.9, 2.4, 0.1, 1}, {1.2, 3.9, 1.2, 1.45}, {2, 5.8, 1.4, 1.75}, {2.3, 8.5, 1.6, 1.55}, {3, 10.7, 0.4, 1.25}}},
    {kNone, kUpper, 18, {{-0.9, 8.8, 0.1, 0.5}, {0.2, 6.9, 2, 0.95}, {2, 5, 3.1, 1.1}, {4.4, 3.2, 2.1, 1.25}, {7.6, 2, 1.6, 1.55}, {10.9, 1.7, 2, 1.8}, {13.7, 3.4, 1.7, 1.9},
                         {13.7, 5.9, 1.5, 1.75}, {11.8, 8.1, 1.3, 1.65}, {10.2, 10.2, 1.5, 1.3}, {9.9, 12.3, 1.7, 1.35}, {11.1, 14.3, 2, 1.75}, {13.4, 14.2, 2, 1.7},
                         {14.2, 12.1, 2, 1.45}, {12.7, 9.1, 2.3, 1.5}, {9.9, 7, 1.9, 1.9}, {9.3, 4.6, 2, 1.7}, {9.9, 2.5, 0.8, 1.3}}},
    {kLarge, kNone, 6, {{6.4, 12, 1, 0.85}, {7.9, 10.4, 2.9, 1.2}, {10.8, 9.2, 3.3, 1.25}, {13.3, 9.3, 3.1, 1.1}, {15.2, 10.8, 1.9, 0.9}, {16.8, 12.7, 0.1, 0.4}}},
    {},
    {kNone, kLarge, 13, {{0.1, 10.9, 0.1, 0.6}, {1.7, 10.5, 1.5, 1.6}, {5.1, 11, 2.4, 1.85}, {6.8, 12.6, 2.2, 1.9}, {6.95, 14.9, 2.2, 2}, {6.8, 17, 2.2, 2.1},
                         {5.8, 18.6, 2.3, 2.45}, {4.5, 19.1, 2.4, 2.65}, {3.1, 18.6, 2.4, 2.45}, {2.15, 16.9, 2.2, 2.1}, {2, 14.7, 2.1, 2}, {2.5, 12.4, 1.3, 1.65},
                         {3.7, 11, 1, 1.3}}},
};
static_assert(std::size(kKnots) == kAll);
// In the second half the hook comes out of the wall where that of the drawing ends, one long root goes from side to side, and a short one over the thick end.
constexpr Knot kOthers[] = {
    {kNone, kUpper, 15, {{5, 3.1, 0.3, 0.8}, {7.7, 2, 1.5, 1.6}, {10.9, 1.8, 1.9, 1.85}, {13.6, 3.4, 2.1, 1.8}, {13.8, 5.9, 1.9, 1.7}, {11.7, 8.1, 2.1, 1.5},
                         {10.1, 10.1, 1.4, 1.25}, {10.1, 12, 2, 1.35}, {11.1, 14.3, 1.9, 1.7}, {13.2, 14, 2.1, 1.7}, {14.1, 12.1, 2, 1.55}, {12.7, 9.1, 2.2, 1.55},
                         {9.9, 6.9, 2.8, 1.85}, {9.3, 4.6, 1.8, 1.7}, {9.9, 2.5, 0.8, 1.3}}},
    {kNone, kNone, 7, {{-0.6, 9.4, 0.6, 0.5}, {1.2, 7.5, 2.1, 1.05}, {3.1, 7.3, 1.9, 1.2}, {6.5, 8.1, 1.9, 1}, {11.8, 9.9, 4.3, 1.35}, {14.1, 9.1, 3, 0.9},
                       {16.5, 8.1, 0.5, 0.7}}},
    {kLarge, kNone, 5, {{7.2, 14.7, 0.6, 0.9}, {8.8, 16.3, 2.3, 1.05}, {11.2, 18, 3.1, 1.25}, {13.5, 18.4, 1.7, 1.1}, {15.9, 17.4, 0.1, 0.6}}},
};
static_assert(std::size(kOthers) == kOverEnd - kUpper + 1);
const Knot& knot_of(int half, int number) { return half && number >= kUpper && number <= kOverEnd ? kOthers[number - kUpper] : kKnots[number]; }

// Where a bend is worn smooth and never dries, a lamp gleams on it: in the drawing a few pale pixels, always at the upper right of a ring or near the end of a short root.
struct Knuckle {
    int root;
    double at[2];  // in each half, so many bends after its first one. The second hook gets there sooner, and over the second thick end lies another root
    double far;    // pixels from its middle to its rim
};
constexpr Knuckle kKnuckles[] = {{kUpper, {5.9, 2.9}, 2.7}, {kUpper, {13.2, 10.2}, 2.1}, {kLarge, {2.9, 2.9}, 2.8}, {kShort, {2.5, 2.5}, 1.8}, {kThickEnd, {1.9, 2.7}, 1.8}};

// How much light they keep from the wall behind them, in rows down it. Between two of these places it changes evenly, so nothing of it has an edge. It is darkest in
// the holes of the knots.
constexpr double kPlaces[] = {-1.5, 1.4, 4.4, 8.4, 12, 15.6, 17.4, 20.4, 24.4, 28, 31.4, 33.5};
constexpr size_t kInside = std::size(kPlaces) - 2, kInHalf = kInside / 2;
constexpr struct Dark {
    double down, much[kInHalf];
} kDark[] = {{-0.5, {0, 0, 0, 0, 0}}, {2.6, {0.35, 0.1, 0.5, 0.75, 0.6}}, {6.4, {0.8, 0.3, 0.55, 0.95, 0.6}}, {10.6, {0.8, 0.8, 0.8, 0.9, 0.6}}, {14.4, {0.8, 0.95, 0.85, 0.9, 0.4}}, {18.4, {0.8, 0.95, 0.8, 0.6, 0.1}}, {22, {0.4, 0.5, 0.7, 0.55, 0}}, {25.2, {0, 0, 0, 0, 0}}};
static_assert(kInside == 2 * kInHalf);

struct Grown {
    struct Worn {
        int root;  // of the net
        double along, down, far;
    };
    RootNet net;
    std::vector<Worn> worn;
    // Large rings that have only a few corners look like cut stones.
    explicit Grown(bool fine) : net(fine, 0.2, 0.06) {}
};

// They are the same in every room.
const Grown& grown(bool fine) {
    static std::unique_ptr<Grown> known[2];
    if (known[fine]) return *known[fine];
    auto all = std::make_unique<Grown>(fine);
    int numbers[2][kAll], count = 0;
    for (int half = 0; half < 2; half++) {
        for (int i = 0; i < kAll; i++) numbers[half][i] = knot_of(half, i).count > 0 && (fine || i >= kHairs) ? count++ : kNone;
    }
    for (int half = 0; half < 2; half++) {
        for (int number = 0; number < kAll; number++) {
            if (numbers[half][number] == kNone) continue;
            const Knot& knot = knot_of(half, number);
            RootBend bends[kMostBends];
            // Like the first one, but no root grows twice.
            const auto own = [&](int i, int which) { return half ? chance(i, number * 4 + which, 462) - 0.5 : 0.0; };
            for (int i = 0; i < knot.count; i++) {
                const RootBend& bend = knot.bends[i];
                bends[i] = {bend.along + half * 16 + 0.5 * own(i, 0), bend.down + 0.5 * own(i, 1), bend.high, bend.wide * (1 + 0.14 * own(i, 2))};
            }
            const auto among = [&](int other) { return other == kNone ? kNone : numbers[half][other]; };
            // The points of a short one would be all of it.
            const RootNet::End end = number == kThickEnd || number == kShort ? RootNet::kRound : RootNet::kPoint;
            const int root = all->net.add(bends, knot.count, {end, end, among(knot.from), among(knot.into), (half * kAll + number) * 1.9});
            for (const Knuckle& knuckle : kKnuckles) {
                if (knuckle.root != number) continue;
                const RootBend middle = root_at(bends, knot.count, knuckle.at[half]);
                all->worn.push_back({root, middle.along, middle.down, knuckle.far});
            }
        }
    }
    all->net.build();
    return *(known[fine] = std::move(all));
}

// Close beside a root the wall is nearly black, more so below it, where it keeps the light of the room away. By that line one tells a root from a wall of its own colour.
void add_shade_beside(Modeller& to, const RootNet& net) {
    constexpr double kDarkest = 0.85, kUnder = 0.5, kWide = 1.5, kBeforeEnd = 1.1;  // pixels: so far it reaches under the root, beside it, and before its end
    constexpr double kLeft = -2.1, kRight = 34.1, kTop = -0.45;                     // but not beyond the place of the drawing on its wall
    const auto is_point = [](const RootNet::Edge& edge) { return edge.across == 0 && edge.below == 0; };  // Here all lines of a root meet.
    const auto is_on_wall = [&](const RootNet::Edge& edge) { return edge.out < 0.2 && (edge.up < 0.1 || is_point(edge)); };  // Hairs are too thin for a line.
    struct Place {
        Vector inside, outside;
        double dark;
    };
    const auto place = [&](const RootNet::Edge& edge, const RootNet::Edge& other) {
        const bool ends = is_point(edge);
        const Vector at{edge.along, edge.down, 0.06}, way = ends ? unit({edge.along - other.along, edge.down - other.down, 0}) : unit({edge.across, edge.below, 0});
        Vector outside = at + way * (ends ? kBeforeEnd : kWide * (1 + std::max(way.y, 0.0)));
        outside.x = std::clamp(outside.x, kLeft, kRight), outside.y = std::max(outside.y, kTop);
        return Place{at - way * kUnder, outside, kDarkest * (ends ? 0.6 : edge.open)};
    };
    for (const RootNet::Face& face : net.faces()) {
        for (const auto& [from, till] : {std::pair{0, 2}, {1, 3}, {3, 2}}) {  // its left side, its right one, and the other side of a point, which has two of them in one face
            const RootNet::Edge &one = face.edges[from], &other = face.edges[till];
            if (!is_on_wall(one) || !is_on_wall(other) || (is_point(one) && is_point(other))) continue;
            const Place a = place(one, other), b = place(other, one);
            if (std::max(a.dark, b.dark) < 0.04) continue;  // Another root lies over it there.
            Modeller::Skin around[] = {{a.inside, {0, 0, 0}, a.dark, {}}, {a.outside, {0, 0, 0}, 0, {}}, {b.outside, {0, 0, 0}, 0, {}}, {b.inside, {0, 0, 0}, b.dark, {}}};
            if (cross(a.outside - a.inside, b.inside - a.inside).z < 0) std::swap(around[0], around[3]), std::swap(around[1], around[2]);
            to.face(around, {10, 1, Matter::kShade, 1, 1});
        }
    }
}

// Their upper sides are a little flat. So the light on them runs along a whole bend, as in the drawing, instead of only being where that is highest.
Vector flat(const Vector& facing) {
    constexpr double kFlat = 0.8, kFrom = 0.2, kTill = 0.7;
    const Vector way = unit(facing);
    return unit({way.x * (1 - kFlat * std::clamp((-way.y - kFrom) / (kTill - kFrom), 0.0, 1.0)), way.y, way.z});
}

// How far a place is from the middle of a knuckle: 1 at its rim
double far_from(const Grown::Worn& worn, const RootNet::Edge& edge) { return std::hypot(edge.along - worn.along, edge.down - worn.down) / worn.far; }

// All along a knuckle its back is turned up to the lamps and the eye, however few corners it has. So what gleams on it is a stroke that follows the bend, as in the drawing.
Vector on_knuckle(const RootNet::Edge& edge, const Vector& facing, double far) {
    constexpr double kUp = 1.6, kAcross = 1.8, kDown = 2.4;
    const double much = std::clamp(2 * (1 - far * far), 0.0, 1.0);
    return unit(facing * (1 - much) + unit({kAcross * edge.across, kDown * edge.below - kUp, 1}) * much);
}

// Their bark is dull. Only their knuckles are worn smooth, and the wood there has the paler colour of the gleam in the drawing. That of the bark is as light as that times `bark_is`.
void add_roots(Modeller& to, double light, double bark_is) {
    constexpr double kYoung = 1.9;  // so much finer is their bark than that of a trunk
    Modeller::Skin around[4];
    // Far away every second of those places is enough.
    const auto next = [&](size_t at, size_t places) { return std::min(at + (to.is_fine() ? 1 : 2), places - 1); };
    for (size_t row = 0; row + 1 < std::size(kDark); row = next(row, std::size(kDark))) {
        for (size_t i = 0; i + 1 < std::size(kPlaces); i = next(i, std::size(kPlaces))) {
            for (size_t k = 0; k < 4; k++) {
                const size_t place = k == 1 || k == 2 ? next(i, std::size(kPlaces)) : i, down = k > 1 ? next(row, std::size(kDark)) : row;
                around[k] = {{kPlaces[place], kDark[down].down, 0.05}, {0, 0, 0}, place > 0 && place <= kInside ? kDark[down].much[(place - 1) % kInHalf] : 0, {}};
            }
            to.face(around, {10, 1, Matter::kShade, 1, 1});
        }
    }
    Paint bark{10, 1, Matter::kWood, light, 1};
    bark.fibres = Modeller::kBark;
    bark.young = kYoung;
    Paint smooth = bark;
    smooth.matter = Matter::kVarnish;
    smooth.column = 11, smooth.row = 2;
    const auto& [net, worn] = grown(to.is_fine());
    add_shade_beside(to, net);
    // What is left of the light where a root meets the wall, and where it goes below another one. The lighter qualities have no other shade at its sides, but so few
    // rings that more dark would cover half of a loop.
    const double beside = to.is_fine() ? 0.42 : 0.22, under = to.is_fine() ? 0.15 : 0.25;
    const Vector eye = to.to_viewer();
    for (const int number : net.order(eye.x, eye.y)) {
        const RootNet::Face& face = net.faces()[static_cast<size_t>(number)];
        for (int i = 0; i < 4; i++) {
            const RootNet::Edge& edge = face.edges[i < 2 ? i : 5 - i];
            around[i] = {{edge.along, edge.down, edge.out}, flat({edge.across * 1.2, edge.below * 1.2, 0.35 + 0.65 * edge.up}), (beside + (1 - beside) * edge.up) * (under + (1 - under) * edge.open), {edge.far + face.root * 13, edge.around + face.root * 5 + 8}};
        }
        bool is_smooth = false;
        for (const Grown::Worn& knuckle : worn) {
            constexpr double kSmooth = 0.75;  // There its bark begins again.
            if (knuckle.root != face.root) continue;
            const bool is_here = std::any_of(std::begin(face.edges), std::end(face.edges), [&](const RootNet::Edge& edge) { return far_from(knuckle, edge) < kSmooth; });
            for (int i = 0; i < 4; i++) {
                const RootNet::Edge& edge = face.edges[i < 2 ? i : 5 - i];
                const double far = far_from(knuckle, edge), wear = edge.up * edge.up * std::max(1 - far * far / (kSmooth * kSmooth), 0.0);
                around[i].facing = on_knuckle(edge, around[i].facing, far);
                if (is_here) around[i].light *= bark_is + (1 - bark_is) * wear;  // At its rim it has the colour of the bark, so one sees no edge there.
            }
            is_smooth = is_smooth || is_here;
        }
        to.face(around, is_smooth ? smooth : bark);
    }
}

}  // namespace

void add_knotted_roots(Modeller& to) { add_roots(to, 1, 0.76); }
void add_wet_roots(Modeller& to) { add_roots(to, 0.92, 0.8); }

}  // namespace beyond
