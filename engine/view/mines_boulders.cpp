#include "view/mines_boulders.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/mines_rock.h"
#include "view/solids.h"

namespace beyond {

namespace {

enum Salt { kJoint = 801, kLap, kOut, kShade, kWest, kEast, kCorner };  // what a number is thrown for; the last one for all of its corners

// Where the light comes from in the game's drawing of such rock: along the wall, out of it, and up
constexpr Vector kLight{-0.50, 0.42, 0.76};

class Layer {
public:
    Layer(StreetTimber& timber, const Boulders& all, const Boulders::Place& place)
        : timber_(timber), all_(all), place_(place), rows_(std::max(static_cast<int>(std::lround((all.high - all.low) / all.tall)), 1)), tall_((all.high - all.low) / rows_) {}

    // The lower ones come first, for the others stand out over them.
    size_t lay() {
        put_back();
        const size_t back = timber_.corners().size();
        for (int row = 0; row < rows_; row++) {
            const std::vector<double> joints = joints_of(row);
            for (size_t i = 0; i + 1 < joints.size(); i++) put_stone(row, joints[i], joints[i + 1], number(row, static_cast<int>(i)));
        }
        return back;
    }

private:
    static int number(int row, int joint) { return row * 211 + joint; }
    double roll(int which, int salt) const { return chance(all_.seed, which, salt); }

    // No stone is much narrower than the others.
    std::vector<double> joints_of(int row) const {
        const double least = 0.55 * all_.wide, shifted = (row % 2 ? 0.5 : 1) * all_.wide;
        std::vector<double> joints{all_.left - all_.laps * roll(number(row, 0), kLap)};
        for (int i = 0;; i++) {
            const double at = all_.left + shifted + i * all_.wide + 0.42 * all_.wide * (roll(number(row, i), kJoint) - 0.5);
            if (at > all_.right - least) break;
            if (at - joints.back() > least) joints.push_back(at);
        }
        joints.push_back(all_.right + all_.laps * roll(number(row, 1), kLap));
        return joints;
    }

    // What one sees between them
    void put_back() {
        constexpr double kPiece = 24, kDark = 0.38, kFar = 0.62;
        shade_ = (all_.fine ? kDark : kFar) * all_.bright;
        const int count = std::max(static_cast<int>(std::lround((all_.right - all_.left) / kPiece)), 1);
        for (int i = 0; i < count; i++) {
            const double from = all_.left + (all_.right - all_.left) * i / count, to = all_.left + (all_.right - all_.left) * (i + 1) / count;
            put({Vector{from, 0, all_.high}, {to, 0, all_.high}, {to, 0, all_.low}, {from, 0, all_.low}}, {1, 1, 1, 1}, 1);
        }
    }

    // Its front is almost flat and looks up a little, and all around it the edges are broken off, until they are behind the stones beside it. There is less light on those.
    // Some have a corner at a side, where they are widest, and some have none.
    void put_stone(int row, double from, double to, int which) {
        constexpr double kUpper = 0.72, kLower = 0.50;  // how much light there is above and below
        const double middle = (from + to) / 2, half = (to - from) / 2 - 0.15, low = all_.low + row * tall_, stands = all_.stands * (0.70 + 0.45 * roll(which, kOut));
        const auto place = [&](int corner, double across, double out, double up, double moves) {  // of a corner, about there
            const double aside = moves * (roll(which, kCorner + 2 * corner) - 0.5), more = moves * (roll(which, kCorner + 2 * corner + 1) - 0.5);
            return Vector{middle + half * std::clamp(across + aside, -1.0, 1.0), out * stands, low + tall_ * (up + 0.6 * more)};
        };
        shade_ = all_.bright * (0.86 + 0.32 * roll(which, kShade));
        middle_ = {middle, -0.3 * stands, low + 0.5 * tall_}, half_ = {half, 1.3 * stands, 0.55 * tall_};
        const Vector left = place(0, -1.05, 0.30, 0.50, 0.3), right = place(1, 1.05, 0.30, 0.50, 0.3);
        if (!all_.fine) {
            const Vector high_left = place(2, -0.88, 0.1, 1.04, 0.3), high_right = place(3, 0.88, 0.1, 1.04, 0.3), low_left = place(4, -0.88, 0.3, 0.02, 0.3), low_right = place(5, 0.88, 0.3, 0.02, 0.3);
            put({low_right, low_left, {left.x, 0.8 * stands, left.z}, {right.x, 0.8 * stands, right.z}}, {kLower, kLower, 1, 1});
            put({high_left, high_right, {right.x, 0.8 * stands, right.z}, {left.x, 0.8 * stands, left.z}}, {kUpper, kUpper, 1, 1});
            return;
        }
        const Vector outer[4] = {place(2, -0.86, 0.1, 1.05, 0.28), place(3, 0.86, 0.1, 1.05, 0.28), place(4, 0.84, 0.24, 0.00, 0.28), place(5, -0.84, 0.24, 0.00, 0.28)};
        const Vector front[4] = {place(6, -0.60, 0.86, 0.74, 0.26), place(7, 0.60, 0.86, 0.74, 0.26), place(8, 0.62, 1, 0.27, 0.26), place(9, -0.62, 1, 0.27, 0.26)};
        put({outer[2], outer[3], front[3], front[2]}, {kLower, kLower, 1, 1});
        put_side(outer[3], left, outer[0], front[0], front[3], roll(which, kWest) < all_.cornered);
        put_side(outer[1], right, outer[2], front[2], front[1], roll(which, kEast) < all_.cornered);
        put({outer[0], outer[1], front[1], front[0]}, {kUpper, kUpper, 1, 1});
        put({front[0], front[1], front[2], front[3]}, {1, 1, 1, 1});
    }
    // One of its sides, from the first corner to the last, which goes to the edge of the front between the other two
    void put_side(const Vector& first, const Vector& widest, const Vector& last, const Vector& beside_last, const Vector& beside_first, bool has_corner) {
        constexpr double kEdge = 0.62;
        if (!has_corner) return put({first, last, beside_last, beside_first}, {kEdge, kEdge, 1, 1});
        put({first, widest, beside_first, beside_first}, {kEdge, kEdge, 1, 1});
        put({widest, last, beside_last, beside_first}, {kEdge, kEdge, 1, 1});
    }

    // Four corners, as the hands of a clock go around it, and how much light each of them has. All of it has one tone, and that of the drawing if there is none given.
    void put(const Vector (&around)[4], const double (&lit)[4], int tone = -1) {
        Vector places[4];
        for (size_t i = 0; i < 4; i++) places[i] = place_(around[i].x, around[i].z, around[i].y);
        const Vector across = cross(places[2] - places[0], places[3] - places[1]);
        if (length(across) < 1e-6) return;
        Vector facing = unit(across);
        if (facing.z < 0) facing = unit(Vector{facing.x, facing.y, 0.02});
        const double bright = std::clamp((dot(facing, kLight) - 0.10) / 0.72, 0.0, 1.0);
        const bool is_stone = tone < 0;
        if (is_stone) tone = std::clamp(static_cast<int>(std::lround(all_.dark + (all_.light - all_.dark) * bright)), 0, 4);
        const Modeller::Paint paint = rock_of_the_mines(shade_, tone);
        for (const size_t i : {size_t{0}, size_t{1}, size_t{3}, size_t{2}}) {
            const Vector at = timber_.place(places[i]), turned = unit(timber_.way(is_stone ? rounded(facing, around[i]) : facing));
            timber_.corners().push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(turned.x, turned.y, 255 * std::min(paint.light * lit[i], 1.0), paint.matter | paint.flags),
                                         static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain)});
        }
    }
    // It has edges, but between those it is round.
    Vector rounded(const Vector& facing, const Vector& at) const {
        constexpr double kRound = 0.6;
        const Vector out{(at.x - middle_.x) / half_.x, (at.y - middle_.y) / half_.y, std::max((at.z - middle_.z) / half_.z, 0.0)};
        return unit(facing * (1 - kRound) + unit(out) * kRound);
    }

    StreetTimber& timber_;
    const Boulders& all_;
    const Boulders::Place& place_;
    const int rows_;
    const double tall_;  // of a row
    double shade_ = 1;
    Vector middle_, half_{1, 1, 1};  // of the present stone: from there it is round, and so far it reaches
};

}  // namespace

size_t lay_boulders(StreetTimber& timber, const Boulders& boulders, const Boulders::Place& place) {
    if (boulders.right - boulders.left < 0.5 || boulders.high - boulders.low < 0.5) return timber.corners().size();
    return Layer(timber, boulders, place).lay();
}

}  // namespace beyond
