#include "view/chest_motion.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace beyond {

namespace {

constexpr double kPi = 3.14159265, kDegree = kPi / 180;

// Steps, and radians in one step or in one step of each step
struct Weights {
    double starts, takes;    // The lid begins to move, and so much later it is at its end.
    double back, falls;      // It comes back with this part of its speed, and is pulled there again.
    double springs, swings;  // how fast the hasp jumps up, and how long it takes to swing there and back
    double rubs, sticks;     // What makes it calm: the air, and its hinge, which holds it as soon as it hangs less askew than this.
    double drags;            // how much of the way of its hinge it feels
    double rattles;          // how fast the first handle is knocked away from the box
};
// They rub so little that one still sees the hasp swing when what was in the chest, which hides it from above, has gone after a second and a half.
constexpr Weights kSmall{2.5, 11.5, 0.19, 1.0 * kDegree, 14 * kDegree, 32, 0.012, 0.6 * kDegree, 0.22, 5.5 * kDegree};
constexpr Weights kLarge{3, 15, 0.17, 0.7 * kDegree, 11.5 * kDegree, 40, 0.012, 0.6 * kDegree, 0.22, 4.6 * kDegree};

using Course = std::array<ChestPose, kChestCalm + 1>;

// Every step in small pieces: the lid is pushed evenly up to its end, and the hasp is a pendulum whose hinge goes with the edge of the lid.
Course course_of(const Weights& weights, const ChestKind& kind) {
    constexpr int kPieces = 32;
    constexpr double kPiece = 1.0 / kPieces, kInto = -11 * kDegree, kFree = 12 * kDegree, kStill = 0.4 * kDegree, kClack = 0.85, kDull = 0.5, kPull = 1.1 * kDegree;
    const double far = kind.deep, long_ = kind.high * 0.2, gravity = std::pow(2 * kPi / weights.swings, 2), open = open_of(kind), push = 2 * open / (weights.takes * weights.takes);
    Course course{};
    ChestPose now;
    double lid_goes = 0, hasp_goes = weights.springs, handles_go[2] = {0, 0}, hinge_goes[2] = {0, 0};
    bool is_there = false;
    for (int step = 0; step < kChestCalm; step++) {
        course[static_cast<size_t>(step)] = now;
        for (int piece = 0; piece < kPieces; piece++) {
            if (step + piece * kPiece < weights.starts) {
                // Only the hasp moves yet.
            } else if (now.lid < open || lid_goes != 0) {
                lid_goes += (is_there ? weights.falls : push) * kPiece;
                now.lid += lid_goes * kPiece;
                if (now.lid >= open) {
                    for (int side = 0; side < 2; side++) handles_go[side] += weights.rattles * (side ? 0.8 : 1) * lid_goes / (push * weights.takes);
                    now.lid = open;
                    lid_goes = lid_goes > kStill ? -weights.back * lid_goes : 0;
                    is_there = true;
                }
            }
            // The way of its hinge, to the front and up
            const double goes[2] = {-far * std::sin(now.lid) * lid_goes, far * std::cos(now.lid) * lid_goes};
            const double pulls = (goes[0] - hinge_goes[0]) * std::cos(now.hasp) + (goes[1] - hinge_goes[1]) * std::sin(now.hasp);
            hinge_goes[0] = goes[0];
            hinge_goes[1] = goes[1];
            hasp_goes -= (gravity * std::sin(now.hasp) + weights.rubs * hasp_goes) * kPiece + weights.drags * pulls / long_;
            const double holds = gravity * weights.sticks * kPiece;
            hasp_goes = std::fabs(hasp_goes) <= holds ? 0 : hasp_goes - std::copysign(holds, hasp_goes);
            now.hasp += hasp_goes * kPiece;
            // While it is shut its plate is behind it, and then the edge of the lid.
            const double least = now.lid < kFree ? 0 : kInto;
            if (now.hasp < least) {
                now.hasp = least;
                hasp_goes = std::max(hasp_goes, -kClack * hasp_goes);
            }
            for (int side = 0; side < 2; side++) {
                double &hangs = now.handles[side], &flies = handles_go[side];
                if (hangs <= 0 && flies <= 0) continue;
                flies -= kPull * kPiece;
                hangs += flies * kPiece;
                if (hangs > 0) continue;
                hangs = 0;
                flies = flies < -kStill ? -kDull * flies : 0;
            }
        }
    }
    // It comes to rest, and does not stop in the middle of what is left of its swing.
    constexpr int kFades = 24;
    for (int step = kChestCalm - kFades; step < kChestCalm; step++) course[static_cast<size_t>(step)].hasp *= static_cast<double>(kChestCalm - step) / kFades;
    course[kChestCalm].lid = open;
    return course;
}

// The part of its way. Fast at first, and a little too far
double lid_of_paper(double since) {
    constexpr double kTakes = 16;
    const double part = std::min(since / kTakes, 1.0);
    return 1 - std::pow(1 - part, 3) + 0.10 * std::sin(kPi * part) * part;
}

}  // namespace

ChestPose pose_of(const ChestKind& kind, double since) {
    if (since <= 0) return {};
    if (since >= kChestCalm) return {open_of(kind), 0, {0, 0}};
    if (kind.is_present) return {open_of(kind) * lid_of_paper(since), 0, {0, 0}};
    static const Course kCourses[] = {course_of(kSmall, kChestTable[0]), course_of(kLarge, kChestTable[2])};
    const Course& course = kCourses[kind.wide > kChestTable[0].wide];
    const size_t step = static_cast<size_t>(since);
    const double part = since - static_cast<double>(step);
    const ChestPose &from = course[step], &to = course[step + 1];
    const auto between = [&](double a, double b) { return a + (b - a) * part; };
    return {between(from.lid, to.lid), between(from.hasp, to.hasp), {between(from.handles[0], to.handles[0]), between(from.handles[1], to.handles[1])}};
}

int lid_near(double part) { return part <= 0 ? 0 : std::min(static_cast<int>(part * kLids) + 1, kLids); }
double part_of(int lid) { return lid == 0 ? 0 : lid == kLids ? 1 : (lid - 0.5) / kLids; }

ChestPlace place_in(const ChestPose& pose, double built, ChestPieces::Piece piece, const Vector* hinges) {
    const Vector east{1, 0, 0}, south{0, 1, 0}, hinge = hinges[piece];
    const Turn lid = turn_around(east, pose.lid - built);
    const auto around = [&](const Turn& turn, const Vector& goes_to) { return ChestPlace{turn, goes_to - turned(hinge, turn)}; };
    switch (piece) {
        case ChestPieces::kLid: return around(lid, hinge);
        // It goes with the edge of the lid and hangs from there.
        case ChestPieces::kHasp: return around(turn_around(east, pose.hasp), hinges[ChestPieces::kLid] + turned(hinge - hinges[ChestPieces::kLid], lid));
        case ChestPieces::kWestHandle: return around(turn_around(south, pose.handles[0]), hinge);
        case ChestPieces::kEastHandle: return around(turn_around(south, -pose.handles[1]), hinge);
        default: return {};
    }
}

}  // namespace beyond
