#include "view/jails.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/chance.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kTile = 8, kSill = 32, kLine = 36;                        // where its stones begin, and the line on which the bars stand
constexpr double kStones = 6.4, kLow = 8.4, kUp = 17.4, kBeam = 27, kHigh = 33;  // how high the stones, both bands and the beam are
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
        const auto paint = [&](int across, int down) { return Paint{column * kTile + across, kSill + down, matter, light, 0.7}; };
        if (is_end) return {paint(3, 5), paint(3, 3), paint(3, 1), paint(1, 1)};
        return {paint(4, 5), paint(4, 3), paint(4, 1), paint(1, 2)};
    }

private:
    const Jail jail_;
};

double lean_at(double z) { return z * 12 / 34; }  // a wall at the side leans so far out up there (Walls::kAside)

// One on every tile, as the game has them. Those beside the walls have a frame, and lean on them.
void add_stones(Modeller& to, const JailFoot& foot, const Colours& colours, bool from_wall, bool to_wall) {
    constexpr double kJoint = 0.14, kInside = 1.7, kFrame = 0.6;
    const int count = static_cast<int>(std::lround((foot.right - foot.left) / kTile));
    for (int number = 0; number < count; number++) {
        const auto by = [&](int which) { return chance(number, static_cast<int>(foot.left), 60 + which); };
        const double left = foot.left + number * kTile, right = left + kTile;
        const bool first = from_wall && number == 0, last = to_wall && number + 1 == count, framed = first || last;
        const double high = kStones - (framed ? 0 : 0.6 * by(4)), top = foot.top + 0.4 * by(2), bottom = foot.bottom - (framed ? 0 : 0.4 * by(3));
        const Tones stone = colours.at((left + right) / 2, Matter::kStone, 0.68 + 0.12 * by(1));
        to.tapered({left + (first ? 0 : kJoint), top, right - (last ? 0 : kJoint), bottom, 0}, {left + (first ? -lean_at(high) : kJoint), top, right + (last ? lean_at(high) : -kJoint), bottom, high}, 1.1,
                   framed || by(5) > 0.4 ? stone.mid : stone.shade, 0.2);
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
            to.rod({{{x, kLine, low}, 1.05}, {{x, kLine, kBeam + 1}, 1.05}}, colours.at(x, kBars, 0.9).mid);
        }
        for (const double z : {kLow, kUp}) {
            const double left = from_wall ? foot.left - lean_at(z) + 0.4 : foot.left + 0.4, right = to_wall ? foot.right + lean_at(z) - 0.4 : foot.right - 0.4;
            // Piece by piece, so that each has the light of its place
            constexpr double kPiece = 24;
            for (double x = left; x < right; x += kPiece) {
                const double until = std::min(x + kPiece, right);
                to.block({x, kLine + 0.4, z}, {until, kLine + 1.7, z + 3.2}, 0.4, colours.at((x + until) / 2, kBars, 0.86).shade);
            }
            for (const double x : bars) {
                if (x > left + 1 && x < right - 1) to.ball({x, kLine + 1.8, z + 1.6}, {1.05, 0.8, 1.05}, colours.at(x, Matter::kSteel, 0.9).mid);
            }
        }
        if (!jail.is_open) continue;
        // A post on each side of the way, with the hinges of a door that is gone
        const double x = part ? foot.left + 2.1 : foot.right - 2.1;
        const Tones iron = colours.at(x, Matter::kSteel, 0.9);
        to.block({x - 1.5, kLine - 1.4, kStones - 1}, {x + 1.5, kLine + 1.9, kBeam + 0.5}, 0.6, iron.shade);
        for (const double z : {kLow + 0.4, kUp + 0.4}) to.block({x - 2, kLine - 1.6, z}, {x + 2, kLine + 2.4, z + 2.4}, 0.6, iron.mid);
    }
    if (!jail.is_open) {
        // The lock
        const double x = middle - 4.5;
        const Tones iron = colours.at(x, Matter::kSteel, 0.9);
        to.block({x - 4, kLine + 1, kLow - 0.6}, {x + 4, kLine + 2.9, kUp + 4}, 0.8, iron.shade);
        to.ball({x, kLine + 2.9, 15.4}, {1.5, 0.5, 1.6}, iron.dark);
        to.block({x - 0.7, kLine + 2.4, 11.4}, {x + 0.7, kLine + 3.2, 15}, 0.2, iron.dark);
        // Its other half, which holds it on the bars
        if (AllAround::is_on()) to.block({x - 3.4, kLine - 1.9, kLow}, {x + 3.4, kLine - 0.6, kUp + 3.4}, 0.4, iron.shade);
    }
    // It ends below the tops of the walls at both sides.
    constexpr double kPiece = 16, kEnd = Jail::kAside * kTile - 14;
    for (double x = kEnd; x < wide - kEnd; x += kPiece) {
        const double until = std::min(x + kPiece, wide - kEnd), at = (x + until) / 2;
        const Tones iron = colours.at(at, Matter::kSteel, 0.9);
        to.block({x, kLine - 2.4, kBeam}, {until, kLine + 2.6, kHigh}, 0.7, iron.dark);
        for (const double z : {kBeam, kHigh - 1.5}) to.block({x, kLine - 2.8, z}, {until, kLine + 3.2, z + 1.5}, 0.4, iron.shade);
        for (const double rivet : {x + 4, x + 12}) {
            if (rivet >= until) continue;
            to.ball({rivet, kLine + 2.8, (kBeam + kHigh) / 2}, {0.9, 0.7, 0.9}, iron.mid);
            if (AllAround::is_on()) to.ball({rivet, kLine - 2.6, (kBeam + kHigh) / 2}, {0.9, 0.7, 0.9}, iron.mid);
        }
    }
}

}  // namespace beyond
