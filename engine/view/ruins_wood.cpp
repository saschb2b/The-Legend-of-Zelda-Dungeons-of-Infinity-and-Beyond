// What stands in the wood around the ancient ruins (storey_ruins.h), on its ground (wood_floor.h): the feet of a few trunks behind the low walls in the south, further
// ones only as shapes in the green haze, the shade of their crowns, and a patch where some sun gets through to the ground.
//
// All of it is a part of what is drawn before the walls, so nothing here can ever hide anything of a room. And one looks down onto its feet from the south: a trunk
// that went up as it does in a wood would end at the wall behind it. So each goes out of sight before it gets there.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/corner_light.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/root_tree.h"
#include "view/solids.h"
#include "view/storey_ruins.h"
#include "view/wood_grain.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kUpPicture = 0.67;  // so far to the north what is a pixel higher is seen before the ground

class Wood {
public:
    Wood(const WoodFloor& ground, const WallFrame& frame, uint32_t dice, bool fine, std::vector<Corner>& to)
        : ground_(ground), plan_(ground.plan()), frame_(frame), dice_(static_cast<int>(dice % 8191)), fine_(fine), to_(to) {}
    bool add(int part);

private:
    double dice(int number, int which) const { return chance(dice_ + number, number * 17, 600 + which); }
    double between(int number, int which, double least, double most) const { return least + (most - least) * dice(number, which); }
    double most_of(double x, double y, double half) const;  // so high something there may be, or one would see it before that wall
    void cloud(double x, double y, double wide, double deep, double turned, PaintBox::Colour colour, double much, int matter = Matter::kShade) const;
    void rise(double x, double y, double half, double from, double to, double much, double less, PaintBox::Colour colour) const;
    void add_far(const std::vector<WoodPlaces::Place>& feet) const;
    void add_foot(double x, double y, int number) const;
    void add_fallen(const WoodPlaces& places) const;
    void add_sun(double x, double y, int number) const;

    const WoodFloor& ground_;
    const RoomPlan& plan_;
    const WallFrame& frame_;
    const int dice_;
    const bool fine_;
    std::vector<Corner>& to_;
};

// What of the ground is drawn after all this would cut it off, so everything ends a little before that. The ground lies lower there than here.
double Wood::most_of(double x, double y, double half) const {
    constexpr double kBefore = 4, kFar = 300;
    const double edge = plan_.last_before(x - half, x + half, y);
    return edge < y - kFar ? 1000 : (y - edge - kBefore) / kUpPicture - (ground_.high_at(x, y) - ground_.high_at(x, edge));
}

// Something soft that lies on the ground, half so wide and so deep. One that gleams (kGleams) is light, which hides nothing and has no edge.
void Wood::cloud(double x, double y, double wide, double deep, double turned, PaintBox::Colour colour, double much, int matter) const {
    constexpr double kOver = 0.4;
    const ShadePaint paint = haze_of(colour);
    const double high = ground_.high_at(x, y) + kOver, right = std::cos(turned), down = std::sin(turned);
    for (int i = 0; i < 4; i++) {
        const double across = i % 2 ? 1 : -1, below = i / 2 ? 1 : -1;
        to_.push_back({static_cast<float>(x + across * wide * right - below * deep * down), static_cast<float>(y + across * wide * down + below * deep * right), static_cast<float>(high),
                       body_colour(across, below, 255 * much, matter), paint.u, paint.v});
    }
}

// A trunk of which one sees nothing but its shape, from one height to the other, and how much of it at both
void Wood::rise(double x, double y, double half, double from, double to, double much, double less, PaintBox::Colour colour) const {
    constexpr double kSoft = 1.25;  // The edges of a shade are soft, so it has to be wider than what throws it.
    const ShadePaint paint = haze_of(colour);
    for (int i = 0; i < 4; i++) {
        const double across = i % 2 ? 1 : -1;
        to_.push_back({static_cast<float>(x + across * half * kSoft), static_cast<float>(y), static_cast<float>(i / 2 ? from : to), body_colour(across, 0, 255 * (i / 2 ? much : less), Matter::kShade), paint.u, paint.v});
    }
}

// All around, one in every field of a net, from the north to the south: the shade of crowns, and trunks where nobody comes near. None of it is seen behind one of the feet:
// the haze that takes that would stand out against it.
void Wood::add_far(const std::vector<WoodPlaces::Place>& feet) const {
    constexpr double kApart = 46, kAround = 130, kFromWall = 30, kShade = 0.42, kTrunk = 0.62, kFoot = 8, kUp = 48;
    constexpr double kHighest = 130, kLeast = 34;
    const double net = fine_ ? kApart : 1.4 * kApart;
    const int across = static_cast<int>(std::ceil((plan_.width * kTile + 2 * kAround) / net)), down = static_cast<int>(std::ceil((plan_.height * kTile + 2 * kAround) / net));
    for (int row = 0; row < down; row++) {
        for (int column = 0; column < across; column++) {
            const int number = row * 64 + column;
            const double x = plan_.x - kAround + (column + dice(number, 1)) * net, y = plan_.y - kAround + (row + dice(number, 2)) * net, way = ground_.way_out(x, y);
            if (way < kFromWall) continue;
            const double wide = between(number, 3, 15, 28), deep = between(number, 4, 9, 16), turned = between(number, 5, -0.6, 0.6), aside = std::hypot(wide * std::cos(turned), deep * std::sin(turned)),
                         down_it = std::hypot(wide * std::sin(turned), deep * std::cos(turned));
            const auto is_behind_foot = [&](double half, double before, double beyond) {
                return std::any_of(feet.begin(), feet.end(), [&](const WoodPlaces::Place& foot) { return std::fabs(foot.x - x) < half + kFoot && y + before > foot.y - kUp && y - beyond < foot.y; });
            };
            if (!plan_.has_last(x - aside, y - down_it, x + aside, y + down_it) && !is_behind_foot(aside, down_it, down_it)) cloud(x, y, wide, deep, turned, PaintBox::kGreenDusk, kShade * between(number, 6, 0.5, 1));
            const double high = std::min(most_of(x, y, 10), kHighest);
            if (is_behind_foot(2 * kFoot, 0, kUpPicture * high)) continue;
            if (dice(number, 7) > 0.62 || high < kLeast) continue;
            const double thick = between(number, 8, 4.5, 8), foot = ground_.high_at(x, y), much = kTrunk * between(number, 9, 0.6, 1) * eased((way - kFromWall) / 16);
            cloud(x, y - 1, thick * 2.1, thick * 1.1, 0, PaintBox::kGreenDusk, 0.8 * much);
            rise(x, y, thick, foot, foot + 0.12 * high, 0.1 * much, much, PaintBox::kGreenDusk);  // It comes out of the ground without a line.
            rise(x, y, thick, foot + 0.12 * high, foot + 0.4 * high, much, 0.8 * much, PaintBox::kGreenDusk);
            rise(x, y, thick * 0.94, foot + 0.4 * high, foot + high, 0.8 * much, 0, PaintBox::kGreenDusk);
        }
    }
}

// A tree like those on the walls (root_tree.h), whose roots all end in the soil, and lie in it to half their height. It stands in the shade of its own crown, and goes out
// of sight on its way up to that.
void Wood::add_foot(double x, double y, int number) const {
    constexpr double kTrunk = 40, kBack = 12, kMost = 62, kShade = 0.2, kHazy = 0.06, kLost = 0.42, kGone = 0.98, kSunk = 2.6, kTilt = 0.07;
    constexpr double kWide = 25, kDeep = 11, kDark = 0.34;  // the ground below it
    const double high = std::min(most_of(x, y, 10), kMost);
    RootTree tree;
    tree.trunk = kTrunk, tree.kept = {{kTrunk - kBack, kTrunk + kBack}};  // Nothing goes over an edge that is not there.
    tree.high = high, tree.seed = dice_ + 31 * number, tree.fine = fine_;
    const WallFrame::Place edge = frame_.at(kTrunk, 0, 0);
    const double ground = ground_.high_at(x, y), wide = between(number, 21, 0.86, 1.12) * (dice(number, 22) < 0.5 ? -1 : 1);
    // No two of them are the same: the soil lies higher at one side, and covers the roots there.
    const double aside = between(number, 23, 0.4, 1) * kTilt * (dice(number, 24) < 0.5 ? -1 : 1), before = between(number, 25, -0.6, 0.2) * kTilt;
    std::vector<Corner> all, bare;
    add_root_tree(frame_, tree, all);
    const ShadePaint bark = haze_of(PaintBox::kVioletBark);
    for (Corner& corner : all) {
        if (corner.v < static_cast<float>(Modeller::kPlain)) continue;  // Its shade ends at that edge, so it gets another one.
        corner.x = static_cast<float>(x + wide * (static_cast<double>(corner.x) - edge.x)), corner.y += static_cast<float>(y - (edge.y - kBack)), corner.z += static_cast<float>(ground - edge.z);
        corner.z += static_cast<float>(aside * (static_cast<double>(corner.x) - x) + before * (static_cast<double>(corner.y) - y));
        const Corner now = WoodGrain::without(corner);
        WoodGrain::move(corner, std::floor(static_cast<double>(bark.u)) - std::floor(static_cast<double>(now.u)), std::floor(static_cast<double>(bark.v)) - std::floor(static_cast<double>(now.v)));
        bare.push_back(corner);
    }
    darken(bare, 0, [&](const Corner&) { return 1 - kShade; });
    cloud(x, y + 2, kWide, kDeep, 0, PaintBox::kGreenDusk, kDark);
    // Where it comes out of the soil one sees nothing of it yet.
    dissolve(bare, 0, [&](const Corner& corner) {
        const double up = static_cast<double>(corner.z) - ground;
        return (1 - kHazy) * eased(up / kSunk) * (1 - eased((up / high - kLost) / (kGone - kLost)));
    });
    to_.insert(to_.end(), bare.begin(), bare.end());
}

// Light that has come through the crowns: a soft glow, and flecks in it that run into each other. They are drawn out the way it falls, large ones where most of it comes
// through and small ones around them, and boughs keep some of it away.
void Wood::add_sun(double x, double y, int number) const {
    constexpr int kSunlight = static_cast<int>(Matter::kShade) | kGleams;
    constexpr double kWide = 27, kDeep = 11, kSlant = 0.32, kGolden = 2.399963, kKept = 0.24;
    const int flecks = fine_ ? 38 : 15;
    const double begins = 2 * kPi * dice(number, 31);
    cloud(x, y, WoodPlaces::kSunWide, WoodPlaces::kSunDeep, 0.1, PaintBox::kLeafLight, 0.16, kSunlight);
    for (int i = 0; i < flecks; i++) {
        const int one = number * 64 + i;
        if (dice(one, 32) < kKept) continue;
        const double far = std::sqrt((i + 0.5) / flecks), way = begins + kGolden * i + between(one, 33, -0.4, 0.4), left = 1 - far * far;
        const double size = (between(one, 34, 1.9, 3) + 4.6 * left * dice(one, 35)) * (fine_ ? 1 : 1.5);
        cloud(x + kWide * far * std::cos(way), y + kDeep * far * std::sin(way), size * 1.35, size * between(one, 36, 0.55, 0.8), kSlant + between(one, 37, -0.25, 0.25), PaintBox::kLeafLight,
              between(one, 38, 0.13, 0.33) * (0.35 + 0.65 * left), kSunlight);
    }
}

// A trunk on the bank, one end lost under the moss. Its wood follows the rise of the ground, like the roots beside it.
void Wood::add_fallen(const WoodPlaces& places) const {
    const double x = places.fallen.x, y = places.fallen.y;
    const double slope = places.slope;
    const auto at = [&](double along, double across, double up) {
        const double right = x + along, down = y + slope * along + across;
        return Vector{right, down, ground_.high_at(right, down) + up};
    };
    cloud(x, y + 2, 35, 10, std::atan(slope), PaintBox::kGreenDusk, 0.62);
    const ModelSpace space{{}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Modeller body(space, fine_, to_);
    Modeller::Paint bark = painted(PaintBox::kVioletBark, Matter::kRoots, 0.73);
    bark.fibres = Modeller::kBark;
    body.rod({{at(5, 0, 1), 2.4}, {at(10, -5, 3), 1.8}, {at(14, -8, 3), 1.3}, {at(20, -9, 0), 0.4}}, bark);
    body.rod({{at(-27, 1, -3), 0.7}, {at(-24, 1, -1), 4.7}, {at(-16, 0, 1), 5.3}, {at(-6, -1, 2), 5}, {at(7, 0, 2.6), 4.4}, {at(21, 0, 1.1), 3.8},
              {at(24, 0, 0), 2.8}, {at(25, 0, -1), 0.2}}, bark);
    body.rod({{at(-16, 2, 2), 2}, {at(-20, 6, 2), 1.7}, {at(-27, 9, 1), 1.1}, {at(-30, 13, 0), 0.3}}, bark);
}

// What is far, then the sun on the ground between the trunks, and then these, each for itself
bool Wood::add(int part) {
    const WoodPlaces places = WoodPlaces::of(ground_, static_cast<uint32_t>(dice_));
    const int feet = static_cast<int>(places.feet.size());
    if (part == 0) {
        add_far(places.feet);
        if (places.has_sun) add_sun(places.sun.x, places.sun.y, 1);
        if (places.has_fallen) add_fallen(places);
    } else if (part <= feet) {
        const WoodPlaces::Place& foot = places.feet[static_cast<size_t>(part - 1)];
        add_foot(foot.x, foot.y, part);
    }
    return part < feet;
}

}  // namespace

WoodPlaces WoodPlaces::of(const WoodFloor& ground, uint32_t dice) {
    constexpr double kApart = 84, kNear = 35, kDeeper = 11, kLeastWay = 26, kBeside = 28;  // A narrow window still shows 60 south of the wall.
    constexpr int kTries = 24;
    WoodPlaces places;
    const RoomPlan& plan = ground.plan();
    const auto between = [&](int number, int which, double least, double most) { return least + (most - least) * chance(static_cast<int>(dice % 8191) + number, number * 17, 600 + which); };
    const double left = plan.x + kRim * kTile, wide = (plan.width - 2 * kRim) * kTile;
    // Never in the middle, and as far from the walls as one still sees it whole
    const double first = between(0, 41, 0, 1) < 0.5 ? 0.08 : 0.56;
    double best = 0;
    for (int i = 0; i < kTries; i++) {
        const double x = left + wide * between(i, 42, first, first + 0.36), edge = plan.south_of(x), y = edge + between(i, 43, 25, 40);
        // The ground that is laid once more over the end of a high wall would cut a piece out of the light.
        if (edge > 1e8 || plan.has_last(x - kSunWide, y - kSunDeep, x + kSunWide, y + kSunDeep)) continue;
        const double way = std::min(ground.way_out(x, y), 40.0) - std::fabs(y - edge - 32);
        if (way > best) best = way, places.sun = {x, y}, places.has_sun = true;
    }
    // A fallen trunk needs one continuous bank, away from the living trees and out of the pool of sun.
    for (int i = 0; i < kTries && !places.has_fallen; i++) {
        const double x = left + wide * between(i, 47, 0.16, 0.84), edge = plan.south_of(x);
        if (edge > 1e8 || (places.has_sun && std::fabs(places.sun.x - x) < 44)) continue;
        const double y = edge + between(i, 48, 24, 31);
        if (plan.has_last(x - 31, y - 14, x + 31, y + 16)) continue;
        bool clear = true;
        for (int step = -3; step <= 3; step++) clear = clear && plan.south_of(x + step * kTile) == edge;
        if (!clear) continue;
        places.fallen = {x, y};
        places.slope = (i % 2 ? -1 : 1) * between(i, 49, 0.18, 0.36);
        places.has_fallen = true;
    }
    // The next one stands somewhere else than the last one. If there is a place for none of them, one stands as far from the sun as it can.
    const auto stand = [&](double x, int number) {
        const double edge = plan.south_of(x), y = edge + between(number, 46, kNear, kNear + kDeeper);
        if (places.has_fallen && std::fabs(x - places.fallen.x) < 35) return;
        if (edge < 1e8 && ground.way_out(x, y) > kLeastWay && std::fabs(x - places.sun.x) > kBeside) places.feet.push_back({x, y});
    };
    int number = 0;
    for (double x = left - 20 + kApart * between(0, 44, 0, 1); x < left + wide + 30; x += kApart * between(number, 45, 0.75, 1.35)) stand(x, ++number);
    for (double way = wide; places.feet.empty() && way > kBeside; way -= kTile) {
        for (const double x : {places.sun.x - way, places.sun.x + way}) {
            if (places.feet.empty() && x > left && x < left + wide) stand(x, ++number);
        }
    }
    return places;
}

double WoodPlaces::sun_at(double x, double y) const {
    constexpr double kWide = 26, kDeep = 13;
    return has_sun ? 1 - eased(std::hypot((x - sun.x) / kWide, (y - sun.y) / kDeep)) : 0;
}

bool add_wood(const WoodFloor& ground, const WallFrame& frame, uint32_t dice, bool fine, int part, std::vector<Corner>& to) { return Wood(ground, frame, dice, fine, to).add(part); }

}  // namespace beyond
