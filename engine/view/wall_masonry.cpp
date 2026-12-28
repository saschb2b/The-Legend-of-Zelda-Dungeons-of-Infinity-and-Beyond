// How hands have laid the stones of a wall (StoneVariety). Each leans a little, now and then one stands out, joints are not upright, and in some of them a small stone sits.
#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/wall_courses.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kLeastLean = 0.4;                // of the most
constexpr double kProud = 0.13, kStands = 0.8, kInRow = 0.28;  // so many stand out, and so far, or in a straight row
constexpr double kLowest = 5;                     // a course in which there is room for a small stone
constexpr double kNarrow = 1.25, kDiffers = 0.8;  // half as wide is one of those at least, and so much wider may it be
constexpr double kWedged = 0.6, kSunk = 0.4, kBelow = 0.4;  // It is so much wider at its head than at its foot, lies so far behind the others, and goes on so far below them.
constexpr int kNumbers = 4096;                    // theirs come after those of all others

double slope(double degrees) { return std::tan(degrees * kPi / 180); }

// So far a stone goes in each of the two ways in which they differ, from -1 to 1. It follows from its light, as in the shader (dice_of_stone, stone_shaders.h).
struct Tint {
    double one, other;
    explicit Tint(double light) : one(of(light, 0.6180340)), other(of(light, 0.7548777)) {}
    double loud() const { return std::hypot(one, other); }
    double from(const Tint& tint) const { return std::hypot(one - tint.one, other - tint.other); }

private:
    static double of(double light, double step) {
        const double number = std::floor(light * 255 + 0.5) * step;
        return (number - std::floor(number)) * 2 - 1;
    }
};

}  // namespace

double WallCourses::Joints::half(int number) const {
    // None sits beside a stone that ends at another wall or is only half a one.
    if (number < 2 || number > count - 2 || chance(number, seed, 63) >= wedges) return 0;
    return kNarrow + kDiffers * chance(number, seed, 64);
}

double WallCourses::Joints::leans(int number, bool behind) const {
    if (number <= 0 || number >= count) return 0;
    if (half(number) > 0) return behind ? kWedged : -kWedged;
    return (chance(number, seed, 65) * 2 - 1) * slant;
}

// Only stones that a mason has cut, and not where one sees nothing of them but what looks up.
void WallCourses::lay_by_hand(const Run& run, const WallCourse& course, Joints& joints) const {
    const bool brick = course.cut.shape == StoneCut::kBrick;
    if (course.cut.seamless || course.high <= course.low || run.is_unseen() || (course.cut.shape != StoneCut::kHewn && !brick)) return;
    const StoneVariety variety = stone_variety(grid_.wall_kind);
    const double high = run.high * (run.risen(course.high) - run.risen(course.low));
    joints.most = static_cast<double>(variety.leans);
    // Blocks that are all alike stand in straight rows, one joint upright over the other.
    if (brick || course.cut.uneven > 0) joints.slant = high * slope(joints.most);
    joints.proud = variety.is_cut ? 0 : joints.slant > 0 ? kStands : kInRow;
    // The foot of a wall is one line, so what lies there lies nearly even.
    joints.free = brick || high > kLowest ? 1 : 0.3;
    if (joints.slant > 0 && !brick && high > kLowest) joints.wedges = static_cast<double>(variety.wedges);
}

WallCourses::Lay WallCourses::lay_of(const Run& run, const Joints& joints, const Place& place) const {
    Lay lay;
    if (joints.most <= 0) return lay;
    lay.first = joints.leans(place.number, true);
    lay.last = joints.leans(place.number + 1, false);
    // In a corner two walls meet, and there it lies even.
    if ((place.first && run.first.kind != End::kUpright) || (place.last && run.last.kind != End::kUpright)) return lay;
    const auto dice = [&](int which) { return chance(place.number, place.seed, which); };
    const double much = slope(joints.most * (kLeastLean + (1 - kLeastLean) * dice(66))), way = 2 * kPi * dice(67);
    lay.turned = much * std::cos(way) * joints.free;
    lay.nods = much * std::sin(way) * joints.free;
    lay.stands = dice(68) < kProud * joints.free ? joints.proud * (0.6 + 0.4 * dice(69)) : 0;
    return lay;
}

// Cut stones are all alike in shape, so their tints alone tell them apart. One with an outermost tint would look like moss or like another stone, and so would two of the same
// tint beside each other, or two that lie far apart. So every second one is thrown first, and each between two of them is thrown until it suits both.
double WallCourses::lit_beside(const WallCourse& course, const Place& place) const {
    constexpr int kThrows = 16, kFirst = 53, kMore = 300;
    constexpr double kLoudest = 1.1, kAlike = 0.5, kApart = 1.5;
    const auto best = [&](int number, auto&& fault) {
        double found = lit(course, chance(number, place.seed, kFirst)), least = fault(Tint(found));
        for (int i = 0; i < kThrows && least > 0; i++) {
            const double light = lit(course, chance(number, place.seed, kMore + i)), much = fault(Tint(light));
            if (much < least) found = light, least = much;
        }
        return found;
    };
    const auto is_loud = [](const Tint& tint) { return std::max(tint.loud() - kLoudest, 0.0); };
    if (place.number % 2 == 0) return best(place.number, is_loud);
    const Tint before(best(place.number - 1, is_loud)), after(best(place.number + 1, is_loud));
    return best(place.number, [&](const Tint& tint) {
        const auto [near, far] = std::minmax({tint.from(before), tint.from(after)});
        return is_loud(tint) + std::max(kAlike - near, 0.0) + std::max(far - kApart, 0.0);
    });
}

// They lie behind the stones beside them, so they come before those.
void WallCourses::add_wedges(const Run& run, const WallCourse& course, const Joints& joints, Place place, double from, double to, std::vector<Corner>& corners) const {
    for (int joint = 2; joint <= joints.count - 2; joint++) {
        const double half = joints.half(joint), middle = joints.at(joint);
        if (half <= 0 || middle + half + kBelow <= from || middle - half - kBelow >= to) continue;
        place.number = kNumbers + joint;
        place.from = middle - half - kBelow;
        place.to = middle + half + kBelow;
        place.lay = {0, 0, -kSunk, -kWedged, kWedged};
        add_stone(run, course, place, false, from, to, corners);
    }
}

}  // namespace beyond
