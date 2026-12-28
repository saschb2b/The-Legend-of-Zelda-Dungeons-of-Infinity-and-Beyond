// The two basins beside the pool of the fairies (fairy_pool.h). They are of the same old stones as the rim around that: eight sides, and in the water of each stands
// she herself, carved (models_fairy.cpp).
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kBrim = 7, kPoured = 5;  // so high are its rim and its water
constexpr double kRimWide = 4;
constexpr Dot kMiddle{16, 19.45};

// It is one shell from the floor over its rim down into its water, and goes around in eight sides: the first one lies in the back, and they follow each other as
// the hands of a clock do. What is further back comes first.
constexpr size_t kSides = 8;
constexpr size_t kBehind[] = {0, 1, 7, 2, 6}, kInFront[] = {3, 5, 4};
constexpr double kMitre = 0.4142;  // so much shorter gets a side at each end for a pixel further in

struct Side {
    Dot from, along, inward;
    double wide;
};
Side side_of(size_t side) {
    // The picture of the pool knows its corners, too (beside_basin in fairy_pool_picture.cpp).
    constexpr double kWide = 15.3, kDeep = 11.25, kCut = 5.3, kLeft = kMiddle.x - kWide, kRight = kMiddle.x + kWide, kBack = kMiddle.y - kDeep, kFront = kMiddle.y + kDeep;
    constexpr Dot kCorners[kSides] = {{kLeft + kCut, kBack}, {kRight - kCut, kBack}, {kRight, kBack + kCut}, {kRight, kFront - kCut}, {kRight - kCut, kFront}, {kLeft + kCut, kFront}, {kLeft, kFront - kCut}, {kLeft, kBack + kCut}};
    const Dot &from = kCorners[side], &until = kCorners[(side + 1) % kSides];
    const double wide = std::hypot(until.x - from.x, until.y - from.y);
    const Dot along{(until.x - from.x) / wide, (until.y - from.y) / wide};
    return {from, along, {-along.y, along.x}, wide};
}

// Hands have laid its stones, so none is quite like the next.
double own(size_t side, int stone, int which) {
    const double all = std::sin(static_cast<double>(side) * 12.99 + stone * 78.23 + which * 37.72) * 437.585;
    return 2 * (all - std::floor(all)) - 1;
}

// A line around it: so far in from its foot, so high, how much light gets there, and the same in a joint between two stones. What is `level` moves with the stone.
struct Line {
    double in, z, light;
    double joint_in, joint_z, joint_light;
    bool level = false;
};

// One course of stones on one side. `joints` say where they meet.
void add_course(Modeller& to, size_t side, std::initializer_list<Line> lines, std::initializer_list<double> joints, const Paint& paint) {
    constexpr double kRound = 0.5;  // so far from a joint a stone is worn
    const Side lies = side_of(side);
    std::vector<double> ends{0};
    for (const double joint : joints) ends.push_back((joint + 0.025 * own(side, static_cast<int>(ends.size()), 2)) * lies.wide);
    ends.push_back(lies.wide);
    const size_t stones = ends.size() - 1;
    // On the left they go from the front to the back.
    for (size_t i = 0; i < stones; i++) {
        const size_t stone = side > kSides / 2 ? stones - 1 - i : i;
        Paint its = paint;
        its.light *= 1 + 0.07 * own(side, static_cast<int>(stone), 0);
        // The lighter qualities have no grooves, but a dark strip at one end of each stone.
        const bool grooved = to.is_fine();
        const double raised = grooved ? 0.16 * own(side, static_cast<int>(stone), 1) : 0;
        const int columns = grooved ? 3 : 2;
        to.lit_surface(columns, static_cast<int>(lines.size()) - 1, its, !AllAround::is_on(), [&](int column, int row) {
            const Line& line = lines.begin()[row];
            const bool joint = column == 0 || column == 3, last = column > 1;
            const double in = joint && grooved ? line.joint_in : line.in, z = joint && grooved ? line.joint_z : line.z + (line.level ? raised : 0);
            // A joint at a corner goes from corner to corner, and all others straight across.
            const size_t end = last ? stone + 1 : stone;
            const double corner = end == 0 ? kMitre * in : end == stones ? -kMitre * in : 0;
            const double at = ends[end] + corner + (column == 1 ? kRound : grooved && column == 2 ? -kRound : 0);
            return Modeller::Lit{{lies.from.x + lies.along.x * at + lies.inward.x * in, lies.from.y + lies.along.y * at + lies.inward.y * in, z}, joint ? line.joint_light : line.light};
        });
    }
}

// One side of it: large stones below, and on them those of the rim, whose joints lie over their middles.
void add_side(Modeller& to, size_t side, const Paint& wall, const Paint& rim) {
    constexpr double kIn = kRimWide - 0.1, kDown = kPoured - 0.25;
    const bool is_corner = side % 2 == 1, is_long = side % 4 == 0;
    const auto add_wall = [&](std::initializer_list<double> joints) { add_course(to, side, {{0.4, 0, 0.62, 0.7, 0, 0.34}, {0.4, 4.95, 0.80, 0.7, 4.95, 0.38}}, joints, wall); };
    const auto add_rim = [&](std::initializer_list<double> joints) {
        if (to.is_fine()) add_course(to, side, {{0, 4.95, 0.60, 0.4, 4.95, 0.34}, {0, 6.35, 0.95, 0.4, 6.05, 0.40}, {0.6, kBrim, 1, 0.8, 6.5, 0.36, true}, {kIn - 0.45, kBrim, 1, kIn - 0.65, 6.5, 0.36, true}, {kIn, kDown, 0.50, kIn - 0.25, kDown, 0.30}}, joints, rim);
        else add_course(to, side, {{0, 4.95, 0.70, 0, 0, 0.36}, {0.15, kBrim, 1, 0, 0, 0.38}, {kIn - 0.15, kBrim, 1, 0, 0, 0.38}, {kIn, kDown, 0.46, 0, 0, 0.30}}, joints, rim);
    };
    if (is_corner) add_wall({0.5}), add_rim({});
    else if (is_long) add_wall({0.17, 0.5, 0.83}), add_rim({0.335, 0.665});
    else add_wall({0.27, 0.77}), add_rim({0.5});
}

}  // namespace

void add_fairy_basin(Modeller& to) {
    // In every cave the same golden stone, as that of the blocks that Link pushes
    constexpr Matter::Kind kStone = Matter::kClay;
    const Paint wall{6, 28, kStone, 1, 1}, rim{4, 12, kStone, 0.86, 1}, water{9, 21, Matter::kGlaze, 0.75, 1};
    // Its rim goes down into the water. That lies lower, so whatever is in front comes after it.
    for (const size_t side : kBehind) add_side(to, side, wall, rim);
    // The shader of the pool draws its water (fairy_pool.h). For an eye that goes around it that lies on this, so nobody ever looks through it into the floor.
    if (AllAround::is_on()) {
        constexpr double kIn = kRimWide - 0.2;
        const auto corner = [&](size_t side) {
            const Side lies = side_of(side);
            return Vector{lies.from.x + lies.along.x * kMitre * kIn + lies.inward.x * kIn, lies.from.y + lies.along.y * kMitre * kIn + lies.inward.y * kIn, kPoured};
        };
        for (const auto& [left, right] : {std::pair<size_t, size_t>{0, 1}, {7, 2}, {6, 3}}) {
            const Vector ends[] = {corner(left), corner(right), corner((left + 7) % kSides), corner(right + 1)};
            to.surface(1, 1, water, [&](double across, double below) { return ends[(across > 0.5 ? 1 : 0) + (below > 0.5 ? 2 : 0)]; });
        }
    }
    add_fairy_statue(to, kPoured);
    for (const size_t side : kInFront) add_side(to, side, wall, rim);
}

}  // namespace beyond
