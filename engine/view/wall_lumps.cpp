// Rock that has grown together in lumps, as around the deep floors of the catacombs, the mines and Moldorm's tower. The game draws the same rows there on all
// four sides of a room: every lump has a broad head that the light lies on, and below it a narrower shank between dark hollows. They stand shoulder to shoulder,
// so nowhere does one look between two of them at something behind.
#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/wall_courses.h"

namespace beyond {

namespace {

double mix(double a, double b, double part) { return a + (b - a) * part; }

// A line around a lump. It lies so high in its row and stands out by such a part of what a head does, in its middle and in the hollow beside it. The smaller `falls`
// is, the broader is the lump there. And so much light from above gets to both.
struct Line {
    double high, out, high_beside, out_beside, falls, open, open_beside, up;
};
// From below: the foot, which goes on behind the heads of the next row, the shank, the lower edge of the head, which hangs over that, its upper one, and what one sees of
// it from above
constexpr Line kOfHeads[] = {
    {-0.16, 0.10, -0.16, -0.20, 2.60, 0.34, 0.04, 0.00}, {0.54, 0.34, 0.62, -0.20, 2.20, 0.62, 0.05, 0.30}, {0.66, 0.96, 0.74, 0.50, 0.32, 0.80, 0.24, 0.44},
    {0.84, 0.86, 0.86, 0.42, 0.40, 1.00, 0.34, 0.66},    {1.04, 0.05, 0.94, -0.05, 0.55, 0.60, 0.24, 1.00},
};
// Of a round one on a slope, where one sees all of it from above
constexpr Line kOfCobbles[] = {
    {-0.10, 0.00, -0.06, -0.25, 1.20, 0.20, 0.03, 0.00}, {0.14, 0.66, 0.24, -0.15, 0.60, 0.46, 0.05, 0.26}, {0.48, 1.00, 0.50, 0.02, 0.42, 0.90, 0.12, 0.50},
    {0.80, 0.80, 0.74, -0.02, 0.50, 1.00, 0.14, 0.74},   {1.06, 0.00, 0.98, -0.25, 0.90, 0.46, 0.06, 1.00},
};
// And of those along its upper edge, which are one shelf there: only the lower ends of its lobes stand out alone
constexpr Line kOfShelf[] = {
    {-0.10, 0.00, -0.02, -0.30, 1.40, 0.20, 0.03, 0.00}, {0.10, 0.70, 0.36, -0.10, 0.70, 0.52, 0.06, 0.26}, {0.38, 1.00, 0.56, 0.52, 0.50, 0.94, 0.42, 0.50},
    {0.70, 0.86, 0.74, 0.66, 0.60, 1.00, 0.84, 0.74},    {1.04, 0.00, 1.02, 0.00, 0.90, 0.72, 0.66, 1.00},
};
// Of a broken one, with a face on either side of its ridge
constexpr Line kOfTeeth[] = {
    {-0.16, 0.05, -0.16, -0.20, 1.00, 0.22, 0.04, 0.00}, {0.26, 0.34, 0.50, -0.15, 1.00, 0.38, 0.05, 0.30}, {0.37, 1.00, 0.62, 0.34, 1.00, 0.86, 0.38, 0.50},
    {0.78, 0.90, 0.80, 0.26, 1.00, 1.00, 0.46, 0.64},    {1.04, 0.05, 0.96, -0.05, 1.00, 0.60, 0.34, 1.00},
};
// The blunt rocks under the peaks slope straight from foot to shoulder. A narrow shank between the two
// would leave a row of black slots visible from the floor. The crown stays as on the other round heads.
constexpr Line kOfBasalt[] = {
    {-0.16, 0.22, -0.16, -0.06, 1.12, 0.34, 0.10, 0.00}, kOfHeads[1], {0.60, 1.00, 0.72, 0.32, 0.32, 0.86, 0.30, 0.50}, kOfHeads[3], kOfHeads[4],
};
// And of one that stands on its end: its foot, both edges of a ledge that the light lies on, what is behind that, and its top, which lies in the shade of what hangs over it
constexpr Line kOfLoaves[] = {
    {-0.05, 0.10, -0.05, -0.20, 0.50, 0.30, 0.05, 0.00}, {0.58, 1.00, 0.54, 0.00, 0.40, 0.62, 0.10, 0.42}, {0.66, 0.92, 0.61, -0.05, 0.40, 1.00, 0.18, 0.56},
    {0.72, 0.36, 0.68, -0.10, 0.45, 0.74, 0.12, 0.70},   {1.03, -0.10, 0.92, -0.15, 0.55, 0.24, 0.06, 1.00},
};

}  // namespace

WallCourses::Stone WallCourses::grow(const Run& run, const WallCourse& course, const Place& place) const {
    constexpr double kAcross[kColumns] = {-1, -0.66, 0, 0.66, 1}, kHalf[kColumns] = {0, 0.40, 0.68, 0.88, 1};
    constexpr double kLopsided = 0.4, kDeeper = 0.80, kOnLow = 0.6, kJoined = 0.3;  // the last but one: a row at the foot of the wall has so much less light than the highest one
    const StoneCut& cut = course.cut;
    // Around a corner that stands out goes a whole one, so each wall has half of it.
    const bool halved = place.first != place.last && (place.first ? run.first : run.last).kind == End::kOuter;
    const double wide = (place.to - place.from) * (halved ? 2 : 1), middle = halved ? (place.first ? place.from : place.to) : (place.from + place.to) / 2;
    const auto differs = [&](int which) { return halved ? 0.0 : chance(place.number, place.seed, which) - 0.5; };
    // Of those that stand on their ends every third or so stands out from below what hangs over them, and there the light lies on its head.
    constexpr double kOften = 0.34, kFurther = 0.35, kInShade = 0.62, kLedges = 0.24, kSlants = 0.16, kAside = 1.6;
    const bool loaf = cut.shape == StoneCut::kLoaf, ahead_of_all = loaf && !halved && chance(place.number, place.seed, 68) < kOften;
    const double taller = 1 + 0.4 * cut.uneven * differs(62) - (place.number % 2 ? course.rises : 0), further = 1 + cut.stands * differs(63) + (ahead_of_all ? kFurther : 0), aside = kLopsided * cut.uneven * differs(64);
    // On a wall at a side one sees them from above, and with the broad front of the others they would be plates there.
    const double narrows = run.way == kEast || run.way == kWest ? kAside : 1;
    // One looks down on a low wall, so there they stand out of that slope, and less.
    const bool is_bank = run.part == WallPart::kLower && run.lean > 0.6 * run.high, low = run.part == WallPart::kLow || is_bank;
    const double deeper = 1 - kDeeper * (1 - course.high / place.highest);
    const double slope = std::hypot(run.lean, run.high), ahead = low ? run.high / slope : 1, over = low ? run.lean / slope : 0, bulge = cut.bulge * (is_bank ? 1 : low ? kOnLow : 1);
    // Of broken rock only some have a point, the others a blunt head. Where long and short ones follow each other the long ones do.
    const bool tooth = cut.shape == StoneCut::kTooth && (course.rises > 0 ? place.number % 2 == 0 : chance(place.number, place.seed, 72) < cut.broken);
    constexpr int kMoldorm = 10;
    const bool basalt = grid_.wall_kind == kMoldorm && !tooth && !is_bank;
    const Line (&lines)[5] = is_bank ? course.high >= 1 ? kOfShelf : kOfCobbles : loaf ? kOfLoaves : tooth ? kOfTeeth : basalt ? kOfBasalt : kOfHeads;
    // Behind the uppermost row nothing closes the notches between its heads, and what stands on it keeps the light from its top. Lumps that hang over it keep it from all of it.
    constexpr double kUnderWall[] = {1, 1, 1, 1, 0.43}, kUnderLumps[] = {1, 0.80, 0.30, 0.20, 0.20}, kAll[] = {1, 1, 1, 1, 1};
    const bool is_last = course.high >= 1, is_storey = run.high <= -static_cast<double>(kLowerFloor) && !is_bank;
    // Over the lower half of a tall wall the feet of the upper one hang down a little, or one would see where they meet.
    constexpr double kHangsDown = 0.1;
    const bool hangs_down = !loaf && run.part == WallPart::kUpper && run.lower > 0 && course.low <= 0;
    const double lowest = hangs_down ? -kHangsDown : 0, longer = hangs_down ? 0.3 + 3.4 * chance(place.number, place.seed, 73) : 1;
    const double (&left)[5] = !is_last ? kAll : is_storey ? kUnderLumps : kUnderWall;
    // Of one that hardly stands out nobody sees that its middle is flat, and of a low one no shank.
    constexpr double kRound = 2, kWithShank = 8;
    const double rounder = !loaf && cut.bulge < 3 ? 1.7 : 1;
    Stone stone;
    for (int i = 0; i < 5; i++) stone.rows[kFoot + i] = i != 1 || is_bank || (!basalt && !run.is_unseen() && run.high * (run.risen(course.high) - run.risen(course.low)) > kWithShank);
    for (int column = 0; column < kColumns; column++) {
        stone.columns[column] = tooth ? column % 2 == 0 : column != kColumns / 2 || (!basalt && bulge > kRound);
        const double across = halved ? kHalf[place.first ? column : kColumns - 1 - column] * (place.first ? 1 : -1) : kAcross[column];
        // In a corner of the room two rows of a slope are one, or a long hollow would lie there. So both have the same outline where they meet.
        const bool is_joined = is_bank && ((column == 0 && place.first && run.first.kind == End::kInner) || (column == kColumns - 1 && place.last && run.last.kind == End::kInner));
        for (int i = 0; i < 5; i++) {
            const Line& line = lines[i];
            // The ledges of two of them never lie in one line, nor is one level.
            const double shelf = loaf && (i == 1 || i == 2) ? kLedges * differs(70) + kSlants * across * differs(71) : 0;
            const double much = std::pow(std::max(1 - across * across * (is_joined ? kJoined : 1), 0.0), line.falls * rounder * narrows), high = line.high * (is_joined ? 1 : i == 4 ? std::max(taller, 1.0) : i > 2 ? taller : i == 0 ? longer : 1) + shelf;
            const double beside = (is_last && i == 4 ? line.high : line.high_beside) * (i == 0 ? longer : 1) + shelf, least = run.is_unseen() ? 0 : -1;
            const double part = run.risen(std::clamp(mix(course.low, course.high, std::max(mix(beside, high, much), least)), lowest, 1.0));
            const double out = course.out + bulge * mix(line.out_beside, line.out * (is_joined ? 1 : further), much);
            Node& node = stone.nodes[column][kFoot + i];
            node.back = run.lean * part - out * ahead;
            node.z = run.high * part + out * over;
            node.along = middle + (across + (is_joined ? 0 : aside * much)) * wide / 2;
            node.across = 0.5 + across * (0.5 - kInside);
            node.up = line.up;
            node.open = mix(line.open_beside, line.open, much) * left[i] * deeper * (0.50 + 0.50 * std::sqrt(std::clamp(part, 0.0, 1.0))) * (loaf && !ahead_of_all && i > 2 ? kInShade : 1);
            // At the ends of a wall it goes along with what it meets there.
            const double behind = run.other * part - out * ahead;
            if (place.first && column < 2) node.along += run.begins(behind, node.z) - place.from;
            if (place.last && column > 2) node.along += run.ends(behind, node.z) - place.to;
        }
    }
    return stone;
}

// What one sees between them, from the edge of the floor to behind the course above them: the dark of a hollow.
void WallCourses::add_hollows(const Run& run, double from, double to, std::vector<Corner>& corners) const {
    constexpr double kBefore = 0.3, kFurther = 0.04;  // the last: of the wall's height
    const double open = run.burnt ? 0.34 : 0.04;
    const WallStyle style = style_of(run);
    double high = 0;
    for (int number = 0; number < style.count && grows(style.courses[number].cut.shape); number++) high = style.courses[number].high + kFurther;
    if (high <= 0) return;
    const auto node = [&](bool right, bool above) {
        const double part = run.risen(above ? std::min(high, 1.0) : 0), z = run.high * part, behind = run.other * part - kBefore;
        return Node{std::clamp(right ? run.ends(behind, z) : run.begins(behind, z), from, to), run.lean * part - kBefore, z, {0, run.high, run.lean}, open, 0.5, 0.25};
    };
    const Node first = node(false, false), last = node(true, false);
    const Stone::Colour colour = run.burnt ? on_top_of(WallStones::kOfBurnt) : colour_of(run, (first.along + last.along) / 2, 0);
    for (const Node& at : {first, last, node(true, true), node(false, true)}) corners.push_back(corner(run, colour, 1, at, true));
}

// All courses of a wall. The heads of lumps stand before the feet of the row above them and before the hollow over them, so those come first.
void WallCourses::add_all(const Run& run, double from, double to, std::vector<Corner>& corners) const {
    const WallStyle style = style_of(run);
    const auto grown = [&](int number) { return number < style.count && grows(style.courses[number].cut.shape); };
    add_hollows(run, from, to, corners);
    for (int first = 0, next = 0; first < style.count; first = next) {
        next = first + 1;
        while (grown(first) && next < style.count && (grown(next) || style.courses[next].out < 0) && grown(next - 1)) next++;
        for (int number = next - 1; number >= first; number--) build(run, number, false, from, to, corners);
    }
}

// A broad head with two rings of faces around it. It is lightest at its edge towards the floor, on which the light lies, and behind that the row above keeps some of it away. Where
// the rock below it is broken, its faces are flat and meet in edges.
void WallCourses::add_boulder(const Run& run, const Boulder& boulder, std::vector<Corner>& corners) const {
    constexpr int kMostSides = 8, kOfBroken = 6, kRings = 3;
    constexpr double kWide[kRings] = {1, 0.92, 0.66}, kHigh[kRings] = {0, 0.62, 1}, kSteep[kRings] = {0.96, 0.78, 0.34}, kOpen[kRings] = {0.20, 0.54, 0.82};
    constexpr double kAround = 6.283185307, kMottled = 0.2, kBehind = 0.34;
    const bool broken = style_of(run).courses[0].cut.shape == StoneCut::kTooth;
    const int sides = broken ? kOfBroken : kMostSides;
    const double turn = kAround / sides, differs = broken ? 0.3 : 0.12, square = broken ? 1 : 0.78;  // the last: a round one is no egg but a stone, which fills its corners
    const auto any = [&](int which) { return chance(boulder.seed, which, 66); };
    const Stone::Colour colour = on_top_of(static_cast<WallStones::Colour>((boulder.burnt ? WallStones::kOfBurnt : WallStones::kOfRows) + boulder.row));
    const auto filling = [&](double part) { return (part < 0 ? -1 : 1) * std::pow(std::fabs(part), square); };
    Node rings[kRings][kMostSides];
    for (int side = 0; side < sides; side++) {
        const double turned = (side + 0.5 + 0.3 * (any(8) - 0.5)) * turn, across = std::cos(turned), ahead = std::sin(turned), reach = 1 + differs * (any(side) - 0.5);
        for (int ring = 0; ring < kRings; ring++) {
            Node& node = rings[ring][side];
            const double far = kWide[ring] * reach, before = ahead * far;
            node.along = boulder.along + filling(across) * far * boulder.wide;
            node.back = boulder.back - filling(ahead) * far * boulder.deep;
            node.z = run.high + boulder.low + boulder.high * kHigh[ring] - (ring < 2 ? boulder.falls * std::max(before, 0.0) : 0) + boulder.tilts_along * (node.along - boulder.along) + boulder.tilts_back * (node.back - boulder.back);
            const Vector upright = unit({across * kSteep[ring] / boulder.wide, ahead * kSteep[ring] / boulder.deep, std::sqrt(1 - kSteep[ring] * kSteep[ring]) / 3.0});
            node.normal = unit({upright.x - boulder.tilts_along * upright.z, upright.y + boulder.tilts_back * upright.z, upright.z});
            node.open = boulder.open * kOpen[ring] * (1 - kBehind * std::clamp(0.5 - 0.7 * ahead, 0.0, 1.0));
        }
    }
    const double lit = 0.985 - kMottled * any(9);
    const bool turned = AllAround::is_on() && !is_turned(run.way);  // Its faces go around the other way than those of a wall.
    const auto add = [&](const Node& a, const Node& b, const Node& c, const Node& d) {
        const Vector across = normal_of({a, b, c, d}), flat = unit(across.z < 0 ? Vector{} - across : across);  // all of it looks up a little
        for (Node node : {a, b, c, d}) {
            if (broken) node.normal = flat;
            corners.push_back(corner(run, colour, lit, node, true));
        }
        if (turned) std::swap(corners.end()[-3], corners.end()[-1]);
    };
    for (int ring = 0; ring + 1 < kRings; ring++) {
        for (int side = 0; side < sides; side++) add(rings[ring][side], rings[ring][(side + 1) % sides], rings[ring + 1][(side + 1) % sides], rings[ring + 1][side]);
    }
    for (int side = 0; side + 1 < sides / 2; side++) add(rings[2][side], rings[2][side + 1], rings[2][sides - 2 - side], rings[2][sides - 1 - side]);
}

}  // namespace beyond
