// What hangs from the tops of walls: the waves and folds of the temple, the thorns of the fortress. The game draws them over the upper part of
// a wall. Here each of them is a body that stands out from the wall and leaves its shade on the stones below.
#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/wall_courses.h"

namespace beyond {

namespace {

double mix(double a, double b, double part) { return a + (b - a) * part; }

}  // namespace

// All heights are parts of the wall's, as they are in its drawing, so on a low wall it lies on the steps as it hangs on a high one.
WallCourses::Stone WallCourses::hang(const Run& run, const WallCourse& course, const Place& place) {
    constexpr double kRoundly[kColumns] = {-1, -0.72, 0, 0.72, 1}, kEvenly[kColumns] = {-1, -0.5, 0, 0.5, 1}, kHalf[kColumns] = {0, 0.4, 0.72, 0.9, 1};
    constexpr double kShade = 0.035;   // so far below it reaches its shade,
    constexpr double kLip = 0.05;      // and so high is its lower edge round
    constexpr double kSink = 1.2;      // pixels that it begins behind the wall's face, below what lies on the top
    const StoneCut& cut = course.cut;
    const double head = place.under > 0 ? 0.1 : 1;  // the light at its upper end
    const bool scale = cut.shape == StoneCut::kScale, fold = cut.shape == StoneCut::kFold, thorn = cut.shape == StoneCut::kThorn;
    // Around a corner that stands out goes a whole one, so each wall has half of it. Only thorns keep to one wall.
    const auto outer = [&](const End& end) { return end.kind == End::kOuter; };
    const bool halved = !thorn && place.first != place.last && outer(place.first ? run.first : run.last);
    const double wide = (place.to - place.from) * (halved ? 2 : 1), middle = halved ? (place.first ? place.from : place.to) : place.from + wide / 2, high = course.high;
    // Long and short thorns follow each other, and no two of them are alike.
    constexpr double kShort = 0.70, kRoot = 0.80;  // the last: so much of its place is as wide as its root
    const double long_by = (place.number % 2 ? kShort : 1) * (0.86 + 0.14 * chance(place.number, place.seed, 55));
    const double low = thorn ? high - (high - course.low) * long_by : course.low, neck = high - course.rises;

    // How wide it is there, which part of the wall that is, how many pixels it stands out, and how much light from above it has
    struct Line { double wide, at, out, open; };
    Stone stone;
    for (int row = 0; row < kRows; row++) stone.rows[row] = row != kFar && (row != kLedge || thorn) && (row != kBack || !fold);
    for (int column = 0; column < kColumns; column++) {
        stone.columns[column] = true;
        const double across = halved ? kHalf[place.first ? column : kColumns - 1 - column] * (place.first ? 1 : -1) : (fold ? kEvenly : kRoundly)[column], round = std::sqrt(1 - across * across), aside = std::fabs(across);
        const double foot = low + (scale ? (1 - round) * course.rises : fold ? aside * course.rises : 0);
        const auto cone = [&](double thick, double up) { return Line{thick, mix(foot, neck, up), 0.4 + (course.out - 0.4 + cut.bulge * round) * thick, 0.9}; };
        const auto line_of_thorn = [&](int row) -> Line {
            switch (row) {
                case kGroove: return cone(0.05, 0);
                case kFoot: return cone(0.26, 0.30);
                case kMiddle: return cone(0.56, 0.66);
                case kEdge: return cone(1, 1);
                case kLedge: return {1, high, course.out + cut.bulge * round * 0.5, 1};
                default: return {1, high, -kSink, 1};
            }
        };
        const auto line_of_scale = [&](int row) -> Line {
            const double out = course.out + cut.bulge * round;
            switch (row) {
                case kGroove: return {1, foot - kShade, 0.1, 0.15};
                case kFoot: return {1, foot, out * 0.7, 0.6};
                case kMiddle: return {1, foot + kLip, out, 0.95};
                case kEdge: return {1, high, course.out + cut.bulge * round * 0.2, head};
                default: return {1, high, -kSink, 1};
            }
        };
        const auto line_of_fold = [&](int row) -> Line {
            const double out = course.out + cut.bulge * (1 - aside);
            switch (row) {
                case kGroove: return {1, foot - kShade, 0.1, 0.15};
                case kFoot: return {1, foot, out, 0.7};
                case kMiddle: return {1, mix(foot, high, 0.5), out * 0.5, 0.9};
                default: return {1, high, 0.1, head};
            }
        };
        for (int row = 0; row < kRows; row++) {
            const Line line = thorn ? line_of_thorn(row) : fold ? line_of_fold(row) : line_of_scale(row);
            const double part = run.risen(line.at), face = std::clamp((line.at - foot) / (high - foot), 0.0, 1.0);
            Node& node = stone.nodes[column][row];
            node.back = run.lean * part - line.out;
            node.z = run.high * part;
            node.along = middle + across * line.wide * (thorn ? kRoot : 1) * wide / 2;
            node.across = 0.5 + across * std::min(wide / 32, 0.5 - kInside);
            // The point of a thorn has no dark line.
            node.up = row == kBack ? 1 : row == kLedge ? 0.6 : row == kEdge ? 0.5 : thorn ? 0.15 + 0.35 * face : 0.5 * face;
            node.open = line.open * (aside >= 1 && row < kEdge ? 0.7 : 1);
            // At the ends of a wall it goes along with what it meets there.
            const double behind = run.other * part - line.out;
            if (place.first && column < 2 && !(thorn && outer(run.first))) node.along += run.begins(behind, node.z) - place.from;
            if (place.last && column > 2 && !(thorn && outer(run.last))) node.along += run.ends(behind, node.z) - place.to;
        }
    }
    return stone;
}

}  // namespace beyond
