#include "view/jails.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/paint_box.h"
#include "view/walls.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kSill = 32, kLine = 36;                                   // where its stones begin, and the line on which the bars stand
constexpr double kStones = 6.4, kRail = 15, kRailHigh = 3.2, kLock = 7.2;  // how high the stones are, and the rail and the lock begin
constexpr double kUnder = Jail::kOver, kLip = 30.4, kTop = 34;             // and how high the wall over it does, its ledges, and how high it is
constexpr int kPrison = 2;                                                 // no other floor has cells
constexpr Matter::Kind kBars = Matter::kClay;  // steel beside a lamp would be as brown as wood

struct Tones {
    Paint dark, shade, mid, light;
};
// The light in the drawing of a room changes from tile to tile, so each part takes the colours of the stones below it.
class Colours {
public:
    explicit Colours(const Jail& jail) : jail_(jail) {}

    Tones at(double x, Matter::Kind matter, double light = 1) const {
        const int half = jail_.half(), last = jail_.tiles - Jail::kAside - 1;
        int column = std::clamp(static_cast<int>(x / kTile), int{Jail::kAside}, last);
        if (jail_.is_open && (column == half - 1 || column == half)) column += column < half ? -1 : 1;
        const bool is_end = column == Jail::kAside || column == last || (jail_.is_open && (column == half - 2 || column == half + 1));
        const auto paint = [&](int across, int down) { return Paint{static_cast<double>(column * kTile + across), kSill + down, matter, light, 0.7}; };
        if (is_end) return {paint(3, 5), paint(3, 3), paint(3, 1), paint(1, 1)};
        return {paint(4, 5), paint(4, 3), paint(4, 1), paint(1, 2)};
    }

private:
    const Jail jail_;
};

double lean_at(double z) { return z * (AllAround::is_on() ? Walls::kUpright : Walls::kAside) / kTop; }

// The wall itself goes on over the opening: a dark top between two ledges, as high as those of the walls that it joins. There its ledges turn into theirs.
class Lintel {
public:
    Lintel(Modeller& to, double wide) : to_(to), wide_(wide), pieces_(static_cast<int>(std::ceil(wide / 16))) {}

    void add() {
        constexpr double kUnlit = 0.34;  // as the capitals of pilasters (models_pilasters.cpp)
        add_ledge(-1);
        level(begins_ - 1, kHalf + 0.1, painted(static_cast<PaintBox::Colour>(PaintBox::kTops + kPrison), Matter::kStone, kUnlit));
        to_.block({begins_ + 0.4, kLine - 1.6, kUnder}, {wide_ - begins_ - 0.4, kLine + 1.8, kLip + 0.4}, 0.2, own_paint(kPrison, 0.42));
        add_ledge(1);
    }

private:
    static constexpr double kHalf = 2;
    // The lintel ends at the jamb. Only the walls seen from above lean outward by twelve pixels.
    const double begins_ = Jail::kAside * kTile - lean_at(kTop) + 0.2;

    void level(double from, double half, const Paint& paint) {
        to_.surface(pieces_, 1, paint, [&](double across, double below) { return Vector{from + (wide_ - 2 * from) * across, kLine + half * (2 * below - 1), kTop}; });
    }
    // From its inner edge over its worn one down to its foot
    void add_ledge(int side) {
        struct Step { double out, z; };
        constexpr Step kSteps[] = {{0, kTop}, {1.0, kTop}, {1.7, kTop - 0.35}, {2, kTop - 1.1}, {2, kLip}};
        constexpr int kLast = static_cast<int>(std::size(kSteps)) - 1;
        to_.surface(pieces_, kLast, own_paint(kPrison, 0.95), [&](double across, double below) {
            const Step& step = kSteps[std::lround((side > 0 ? below : 1 - below) * kLast)];
            const double from = begins_ + step.out;
            return Vector{from + (wide_ - 2 * from) * across, kLine + side * (kHalf + step.out), step.z};
        });
    }

    Modeller& to_;
    const double wide_;
    const int pieces_;
};

// One on every tile, as the game has them. Those beside the walls have a frame, and lean on them.
void add_stones(Modeller& to, const JailFoot& foot, const Colours& colours, bool from_wall, bool to_wall) {
    constexpr double kJoint = 0.14, kInside = 1.7, kFrame = 0.6;
    const int count = static_cast<int>(std::lround((foot.right - foot.left) / kTile));
    for (int number = 0; number < count; number++) {
        const auto by = [&](int which) { return chance(number, static_cast<int>(foot.left), 60 + which); };
        const double left = foot.left + number * kTile, right = left + kTile;
        const bool first = from_wall && number == 0, last = to_wall && number + 1 == count, framed = first || last;
        const double high = kStones - (framed ? 0 : 0.6 * by(4)), top = foot.top + 0.4 * by(2), bottom = foot.bottom - (framed ? 0 : 0.4 * by(3));
        const Tones stone = colours.at((left + right) / 2, Matter::kStone, 0.72 + 0.05 * by(1));
        to.tapered({left + (first ? 0 : kJoint), top, right - (last ? 0 : kJoint), bottom, 0}, {left + (first ? -lean_at(high) : kJoint), top, right + (last ? lean_at(high) : -kJoint), bottom, high}, 1.1,
                   stone.mid, 0.2);
        if (!framed) continue;
        to.block({left + kInside, foot.top + kInside, high - 0.4}, {right - kInside, foot.bottom - kInside, high + 0.2}, 0.1, stone.dark);
        to.cord(rounded(left + kInside, foot.top + kInside, right - kInside, foot.bottom - kInside, 0.4), high + 0.2, kFrame, stone.light);
    }
}

}  // namespace

JailFoot jail_foot(const Jail& jail, int part) {
    const double left = Jail::kAside * kTile, right = (jail.tiles - Jail::kAside) * kTile, middle = jail.half() * kTile;
    if (!jail.is_open) return {left, kSill, right, kSill + kTile};
    return part ? JailFoot{middle + kTile, kSill, right, kSill + kTile} : JailFoot{left, kSill, middle - kTile, kSill + kTile};
}

void build_jail(Modeller& to, const Jail& jail) {
    const Colours colours(jail);
    const double wide = jail.tiles * kTile, middle = jail.half() * kTile;
    const int parts = jail.is_open ? 2 : 1;
    for (int part = 0; part < parts; part++) {
        const JailFoot foot = jail_foot(jail, part);
        const bool from_wall = part == 0, to_wall = part == parts - 1;
        add_stones(to, foot, colours, from_wall, to_wall);
        // The bars stand where they are drawn: at the right end of a tile, and on the other side of the way at the left one.
        std::vector<double> bars;
        const double first = part ? foot.left + 1.5 : foot.left - 1.5;
        for (double x = first; x < foot.right + (to_wall ? kTile : 0) - 1; x += kTile) bars.push_back(x);
        for (const double x : bars) {
            const double aside = std::max(foot.left - x, x - foot.right), low = from_wall || to_wall ? std::max(kStones - 1, aside > 0 ? aside * 34 / 12 : 0.0) : kStones - 1;
            to.rod({{{x, kLine, low}, 1.05}, {{x, kLine, kUnder + 1}, 1.05}}, colours.at(x, kBars, 0.9).mid);
        }
        // One rail holds them. Its ends are cut at an angle and go into the walls. Piece by piece, so that each has the light of its place
        constexpr double kPiece = 24, kEnds = kRail + kRailHigh;
        const auto left = [&](double z) { return from_wall ? foot.left - lean_at(z) + 0.2 : foot.left + 0.4; };
        const auto right = [&](double z) { return to_wall ? foot.right + lean_at(z) - 0.2 : foot.right - 0.4; };
        const double begins = left(kRail), ends = right(kRail);
        for (double x = begins; x < ends; x += kPiece) {
            const double until = std::min(x + kPiece, ends);
            to.tapered({x, kLine + 0.4, until, kLine + 1.9, kRail}, {x > begins ? x : left(kEnds), kLine + 0.4, until < ends ? until : right(kEnds), kLine + 1.9, kEnds}, 0.4,
                       colours.at((x + until) / 2, kBars, 0.86).shade);
        }
        for (const double x : bars) {
            if (x > begins + 1 && x < ends - 1) to.ball({x, kLine + 2, kRail + kRailHigh / 2}, {1.0, 0.7, 1.0}, colours.at(x, Matter::kSteel, 0.9).mid);
        }
        if (!jail.is_open) continue;
        // A post on each side of the way, with the hinges of a door that is gone
        const double x = part ? foot.left + 2.1 : foot.right - 2.1;
        const Tones iron = colours.at(x, Matter::kSteel, 0.9);
        to.block({x - 1.5, kLine - 1.4, kStones - 1}, {x + 1.5, kLine + 2.1, kUnder + 0.5}, 0.6, iron.shade);
        for (const double z : {kStones + 2, kRail + 0.4}) to.block({x - 2, kLine - 1.6, z}, {x + 2, kLine + 2.6, z + 2.4}, 0.6, iron.mid);
    }
    if (!jail.is_open) {
        // The lock hangs below the rail.
        const double x = middle - 4.5;
        const Tones iron = colours.at(x, Matter::kSteel, 0.9);
        to.block({x - 3.6, kLine + 1, kLock}, {x + 3.6, kLine + 2.9, kRail + 1}, 0.8, iron.shade);
        to.ball({x, kLine + 2.9, kLock + 5.2}, {1.4, 0.5, 1.5}, iron.dark);
        to.block({x - 0.7, kLine + 2.4, kLock + 1.6}, {x + 0.7, kLine + 3.2, kLock + 5}, 0.2, iron.dark);
        // Its other half, which holds it on the bars
        if (AllAround::is_on()) to.block({x - 3.2, kLine - 1.9, kLock + 0.6}, {x + 3.2, kLine - 0.6, kRail + 0.6}, 0.4, iron.shade);
    }
    Lintel(to, wide).add();
}

}  // namespace beyond
