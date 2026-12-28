#include "view/storey_house.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>
#include <utility>

#include "view/chance.h"
#include "view/corner_light.h"
#include "view/house_rooms.h"
#include "view/house_stores.h"
#include "view/house_walls.h"
#include "view/storey_mason.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Bay = UpperStorey::Bay;
using Fibres = Modeller::Fibres;

constexpr UpperStorey::Rhythm kRhythm{37, 26, 38, 8, 12, 3, false};
constexpr StoreyMason::Dusk kDusk{0.0105, 0.030, 0.015};
// Over the crown of the wall below: the end of the sill, the plate, and what stands on that
constexpr double kSill = 2.6, kPlate = 30, kRoof = kPlate + 6.5;
constexpr double kPost = 2.6;               // half as wide as one
constexpr double kLeans = 0.10;             // so far does the roof come in for every pixel further up. More, and it would hide the room (upper_storey.h)
constexpr double kBoardHigh = 6.4, kBoarded = 84;  // of the boards under the roof, up to where nobody can tell one from the other
constexpr double kPurlin = 52;              // so high over the plate one lies across the rafters
constexpr double kLap = 0.9;                // Each of them stands out over the one below it by that.
constexpr double kRoofOut = 0.6, kRafterDeep = 3.1;
constexpr double kNeck = 7.4;               // half as wide as a chimney above its hood
constexpr double kMantel = 44.6;            // so high over the floor that one lies (add_fireplace in furniture_stoves.cpp)
// Smoke and hands have made the oak dark, and lime gets the colour of honey over a hearth.
constexpr PaintBox::Colour kOak = PaintBox::kSpice, kOldOak = PaintBox::kUmber, kLime = PaintBox::kTan;
constexpr double kOfOak = 0.62, kOfLime = 0.60;
constexpr Matter::Kind kTrowelled = Matter::kFigure;  // without the structure that all kinds of stone have

class HouseWall : public StoreyMason {
public:
    HouseWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, kDusk) {}
    void build() const;

private:
    static Paint wood(PaintBox::Colour colour, double light, Fibres fibres = Modeller::kByItself) {
        Paint paint = painted(colour, Matter::kWood, light * (colour == kOak ? kOfOak : 1), 1);
        paint.fibres = fibres;
        return paint;
    }
    double dice(double place, int which) const { return chance(static_cast<int>(std::floor(place)) + (static_cast<int>(run_.side) + (run_.between ? 4 : 0)) * 977, static_cast<int>(site_.dice % 4093), which); }
    void field(double from, double to) const;
    void boards(double low, double high, double tall, double out, double leans, const std::vector<double>& places, PaintBox::Colour colour, double light) const;
    void post(double place) const;
    // At an end of the wall, where that meets another one: half of a beam, up to the line between the two. `out`: how far it stands out at each height
    template <typename Out>
    void corner(double end, double wide, double low, double high, const Paint& paint, Out&& out) const;
    void brace(double place, int side) const;
    void roof(const std::vector<double>& posts, const std::vector<double>& places) const;
    void purlin(const std::vector<double>& places) const;
    const Vector* hearth_near(double place, double within) const;
    void chimney(const Vector& fire) const;
    void mantel(const Vector& fire) const;
    void hang() const;
    double before(const Vector& fire) const;
    void warm(size_t first) const;
    template <typename Place>
    void sheen(double low, double high, double much, Place&& place) const;
    template <typename Out>
    void sheen_along(double low, double high, double much, Out&& out) const;
};

// Plaster that a hand has laid between two posts: it is nowhere quite level.
void HouseWall::field(double from, double to) const {
    const double left = std::min(right_of(from), right_of(to)), right = std::max(right_of(from), right_of(to));
    const int across = site_.fine ? std::max(static_cast<int>((right - left) / 7), 2) : 1, down = site_.fine ? 5 : 1;
    at(0.92).surface(across, down, painted(kLime, kTrowelled, kOfLime, 1), [&](double a, double b) {
        const double x = left + (right - left) * a, z = kPlate + 1 + (kSill - 1 - kPlate) * b;
        const double bends = 0.42 * std::sin(x * 0.29 + 1.3 * std::sin(z * 0.21)) + 0.34 * std::sin(z * 0.37 - x * 0.13 + 2.1);
        return Vector{x, -1.7 + bends, z};
    });
}

// Each lies a little over the one below it, so one sees its lower edge.
void HouseWall::boards(double low, double high, double tall, double out, double leans, const std::vector<double>& places, PaintBox::Colour colour, double light) const {
    const int rows = std::max(static_cast<int>(std::lround((high - low) / tall)), 1);
    for (int row = 0; row < rows; row++) {
        const double foot = low + (high - low) * row / rows, top = low + (high - low) * (row + 1) / rows, own = 0.86 + 0.28 * dice(foot * 7, 11);
        const auto at_height = [&](double z) { return out + leans * (z - low); };
        moulding({{foot - 0.2, at_height(foot) - 0.6}, {foot, at_height(foot) + kLap}, {top, at_height(top)}}, places, wood(colour, light * own, Modeller::kAlongFirst));
    }
}

// Hewn, so no two of them are quite alike.
void HouseWall::post(double place) const {
    const double x = right_of(place), wide = kPost * (0.92 + 0.2 * dice(place, 21)), turned = 0.5 * (dice(place, 22) - 0.5);
    Modeller model = at(0.95);
    const Paint paint = wood(kOak, 0.96 + 0.1 * dice(place, 23), Modeller::kAlongSecond);
    model.tapered({x - wide, -2, x + wide, 2.0, kSill - 0.4}, {x - wide * 0.94 + turned, -2, x + wide * 0.94 + turned, 2.0, kPlate + 0.6}, 0.7, paint);
    // The pegs that hold it
    if (!site_.fine) return;
    for (const double z : {kSill + 3.2, kPlate - 3.4}) model.ball({x + turned / 2 + 0.6 * (dice(place + z, 24) - 0.5), 2.1, z}, {0.55, 0.35, 0.55}, wood(PaintBox::kUmber, 1));
}

template <typename Out>
void HouseWall::corner(double end, double wide, double low, double high, const Paint& paint, Out&& out) const {
    const double inward = end == run_.from ? wide : -wide, half = right_of(inward) > 0 ? 1 : -1;
    at(0.95).mantle(2, 4, paint, [&](double across, double above) {
        const int point = static_cast<int>(std::lround(across * 2));
        const double z = low + (high - low) * above, front = out(z), line = right_of(meets(end, front)), inside = line + half * wide;
        // From the left to the right
        if (half > 0) return Vector{point == 0 ? line : inside, point == 2 ? -2.0 : front, z};
        return Vector{point == 2 ? line : inside, point == 0 ? -2.0 : front, z};
    });
}

// From the post up to the plate. It has grown a little crooked.
void HouseWall::brace(double place, int side) const {
    constexpr double kHalf = 1.45, kFront = 1.25, kFar = 10.5, kDown = 17;
    const double x = right_of(place), more = 1 + 0.2 * (dice(place + side, 31) - 0.5), bow = 1.1 * (dice(place + side, 32) - 0.3);
    const Dot from{x + side * (kPost - 0.8), kPlate - kDown * more}, to{x + side * (kPost + kFar * more), kPlate + 1.2}, bend{(from.x + to.x) / 2 - side * bow, (from.y + to.y) / 2 + bow};
    constexpr double kSection[][2] = {{-1, -2}, {-1, kFront - 0.5}, {-0.72, kFront}, {0.72, kFront}, {1, kFront - 0.5}, {1, -2}};
    constexpr int kSides = static_cast<int>(std::size(kSection)) - 1;
    at(0.92).mantle(kSides, site_.fine ? 4 : 2, wood(kOak, 0.94, Modeller::kAlongSecond), [&](double across, double above) {
        const double t = above, s = 1 - t;
        const Dot on{s * s * from.x + 2 * s * t * bend.x + t * t * to.x, s * s * from.y + 2 * s * t * bend.y + t * t * to.y};
        const Dot way{2 * s * (bend.x - from.x) + 2 * t * (to.x - bend.x), 2 * s * (bend.y - from.y) + 2 * t * (to.y - bend.y)};
        const double long_way = std::hypot(way.x, way.y);
        const double* const point = kSection[std::lround(across * kSides)];
        // To its right as one looks up along it
        return Vector{on.x + kHalf * point[0] * way.y / long_way, point[1], on.y - kHalf * point[0] * way.x / long_way};
    });
}

// How far it stands from this wall, or below 0 where it is behind that
double HouseWall::before(const Vector& fire) const { return run_.out() * ((run_.is_across() ? fire.y : fire.x) - run_.at); }

// And its colour lies on them. `place(across, z)` says where a flat part of the roof is, from its left end to its right one, and `much` how much of that light it gets. A hearth is open to
// the south, so it shines on the walls at its sides further down there, and on the one behind it with what comes back from the room.
template <typename Place>
void HouseWall::sheen(double low, double high, double much, Place&& place) const {
    constexpr double kWide = 122, kOver = 34, kHigh = 122, kFar = 112, kStrong = 0.50, kInto = 44, kBack = 0.55;  // brightest so high over the plate, and nothing that much further up
    constexpr double kAllOfIt = 4;  // It does not get weaker with the height as the light on a body does.
    for (const Vector& fire : site_.hearths) {
        const double middle = run_.is_across() ? fire.x : fire.y + kInto, strong = much * kStrong * (is_north() ? kBack : 1) * (1 - before(fire) / kFar), until = std::min(high, kRoof + kOver + kHigh);
        const auto aside = [&](double across, double z) { return (right_of(place(across, z).x) - middle) / kWide; };
        if (before(fire) <= 0 || strong < 0.01 || low >= until || std::min(std::fabs(aside(0, low)), std::fabs(aside(1, low))) >= 1) continue;
        Paint light = painted(PaintBox::kEmber, Matter::kShade, strong, 1);
        light.flags = kGleams;
        const auto height = [&](double below) { return until + (low - until) * below; };
        at(kAllOfIt).glow(1, 1, light, [&](double across, double below) { return place(across, height(below)); },
                          [&](double across, double below) { return Vector{aside(across, height(below)), (height(below) - kRoof - kOver) / kHigh, 1}; });
    }
}

// The same on what goes all along the wall, as far out as `out` says
template <typename Out>
void HouseWall::sheen_along(double low, double high, double much, Out&& out) const {
    constexpr double kLong = 90;  // of one face of it. How far it is from the hearth may not be more than twice as far as the light goes (Modeller::glow).
    const int parts = std::max(static_cast<int>(std::ceil((run_.to - run_.from) / kLong)), 1);
    for (int i = 0; i < parts; i++) {
        const auto end = [&](int number, double z) { return meets(number == parts ? run_.to : number ? run_.from + (run_.to - run_.from) * number / parts : run_.from, out(z)); };
        sheen(low, high, much, [&](double across, double z) {
            const double left = left_end(end(i, z), end(i + 1, z)), right = left_end(end(i + 1, z), end(i, z));
            return Vector{left + (right - left) * across, out(z), z};
        });
    }
}

// Rafters with boards on them, up into the dark. There is none where a chimney goes out.
void HouseWall::roof(const std::vector<double>& posts, const std::vector<double>& places) const {
    constexpr double kOut = kRoofOut, kRafter = 1.9, kDeep = kRafterDeep;
    const double top = this->top();
    boards(kRoof - 1, kRoof - 1 + kBoarded, kBoardHigh, kOut, kLeans, places, kOldOak, 0.86);
    const double from = kRoof - 1 + kBoarded, out = kOut + kLeans * kBoarded;
    if (from < top) moulding({{from, out}, {top, out + kLeans * (top - from)}}, places, wood(kOldOak, 0.8, Modeller::kAlongFirst));
    sheen_along(kRoof, top, 0.45, [&](double z) { return kOut + kLap + 0.2 + kLeans * (z - kRoof); });
    std::vector<double> rafters;
    for (size_t i = 0; i < posts.size(); i++) {
        rafters.push_back(posts[i]);
        if (i + 1 < posts.size()) rafters.push_back((posts[i] + posts[i + 1]) / 2);
    }
    Modeller model = at(0.9);
    const double high = std::min(top, kRoof + 150);
    // In a corner one goes up along the line in which both halves of the roof meet.
    const auto before_boards = [&](double z) { return kOut + kDeep + kLeans * (z - kRoof); };
    for (const auto& [end, meets_there] : {std::pair{run_.from, run_.begins}, {run_.to, run_.ends}}) {
        if (meets_there != 0) corner(end, 4.4, kRoof - 0.5, high, wood(kOldOak, 0.95, Modeller::kAlongSecond), before_boards);
    }
    for (const double place : rafters) {
        if (hearth_near(place, kNeck + 2.4)) continue;
        const double x = right_of(place), more = 0.3 * dice(place, 41);
        const auto front = [&](double z) { return before_boards(z) + more; };
        model.mantle(3, 4, wood(kOldOak, 0.95 + 0.1 * dice(place, 42), Modeller::kAlongSecond), [&](double across, double above) {
            const int side = static_cast<int>(std::lround(across * 3));
            const double z = kRoof - 0.5 + (high - kRoof) * above * above;
            return Vector{x + (side < 2 ? -kRafter : kRafter), front(z) - (side == 0 || side == 3 ? kDeep + 1 : 0), z};
        });
        sheen(kRoof, high, 1, [&](double across, double z) { return Vector{x + (2 * across - 1) * kRafter, front(z) + 0.1, z}; });
        for (const int side : {-1, 1}) {
            sheen(kRoof, high, 0.40, [&](double across, double z) { return Vector{x + side * (kRafter + 0.1), front(z) - kDeep * (side > 0 ? across : 1 - across), z}; });
        }
    }
}

// The beam that lies across them
void HouseWall::purlin(const std::vector<double>& places) const {
    const double low = kRoof + kPurlin, before = kRoofOut + kRafterDeep + 0.6 + kLeans * kPurlin;
    moulding({{low, before - 3}, {low, before + 1.8}, {low + 0.7, before + 2.5}, {low + 4.6, before + 2.9}, {low + 5.2, before + 2.3}, {low + 5.4, before - 2}}, places, wood(kOldOak, 1, Modeller::kAlongFirst));
    sheen_along(low + 0.7, low + 4.6, 0.8, [&](double z) { return before + 2.6 + 0.4 * (z - low - 0.7) / 3.9; });
}

// A hearth at this wall, not further than that from a place along it
const Vector* HouseWall::hearth_near(double place, double within) const {
    constexpr double kDeepest = 30;  // in front of the wall. One that stands further away is free in the room.
    for (const Vector& fire : site_.hearths) {
        if (is_north() && std::fabs(fire.x - place) < within && fire.x > run_.from && fire.x < run_.to && fire.y > run_.at && fire.y < run_.at + kDeepest) return &fire;
    }
    return nullptr;
}

// Somewhere the smoke of a hearth has to go. A hood stands on its mantel, black at the foot, gets narrow, and goes on as a chimney between the timbers and out through the roof. It is built of the
// two stones of the hearth: the green one in courses, the pale one at the corners and as a band around the neck, with a green stone in it as in the capitals below.
void HouseWall::chimney(const Vector& fire) const {
    constexpr double kMantelBack = 4.9, kOnMantel = 1.6;  // behind the middle of the fire
    constexpr double kFront = 8.4, kWide = 12.4, kHood = 21, kBand = 2.6, kJoint = 0.44, kSunk = 0.4;
    const double deepest = std::max(fire.y - kMantelBack + kOnMantel - run_.at, kFront);
    const double x = right_of(fire.x), foot = kMantel + floor(), neck = foot + kHood, high = std::min(top(), kRoof + kPurlin + 4), tall = site_.fine ? 5.2 : 10.4;
    const Modeller model = at(0.98);
    const auto narrow = [&](double z) { return std::clamp((z - foot - 2.5) / (kHood - 4), 0.0, 1.0); };
    const auto half_at = [&](double z) { return kWide + (kNeck - kWide) * narrow(z); };
    const auto front_at = [&](double z) { return deepest + (kFront - deepest) * narrow(z); };
    // How much of its light the soot has left
    const auto clean = [&](double z, double off) { return 1 - 0.62 * std::exp(-(z - foot) / 8) * std::exp(-off * off / 60); };
    const auto stone = [&](PaintBox::Colour colour, double light, double z, double off) { return painted(colour, Matter::kStone, light * clean(z, off), 1); };
    const auto course = [&](double low, double next, int row) {
        const double z = (low + next) / 2, half = half_at(z), foot_half = half_at(low), top_half = half_at(next);
        // Each stone follows the slope of the hood. `from` and `to` are as wide as in the middle of the course.
        const auto lay = [&](double from, double to, bool pale, int number) {
            const double own = dice(fire.x + row * 7 + number, 61), out = 0.6 * (own - 0.5) + (pale ? 0.4 : 0), off = std::fabs((from + to) / 2);
            Modeller one = model;
            const auto level = [&](double wide, double front, double at) { return Modeller::Level{x + from * wide / half + kJoint / 2, -2, x + to * wide / half - kJoint / 2, front + out, at}; };
            one.tapered(level(foot_half, front_at(low), low), level(top_half, front_at(next), next - kJoint), site_.fine ? 0.7 : 0.5,
                        pale ? stone(PaintBox::kCreamStone, 0.38 + 0.11 * own, z, off) : stone(PaintBox::kMossyStone, 0.55 + 0.27 * own, z, off), site_.fine ? 0.2 : 0);
        };
        // The mortar lies back between them, mossy and dark as in the piers of the hearth
        Modeller behind = model;
        behind.tapered({x - foot_half + kSunk, -2, x + foot_half - kSunk, front_at(low) - kSunk, low}, {x - top_half + kSunk, -2, x + top_half - kSunk, front_at(next) - kSunk, next}, 0.1, stone(PaintBox::kMossyStone, 0.36, z, 0));
        // At one corner a long stone and at the other one a short one, and the other way around in the next course
        const double left = row % 2 ? 2.7 : 4.1, right = row % 2 ? 4.1 : 2.7, middle = (left - right) / 2 + 2.4 * (dice(fire.x + row, 62) - 0.5);
        lay(-half, -half + left, true, 0);
        lay(-half + left, middle, false, 1);
        lay(middle, half - right, false, 2);
        lay(half - right, half, true, 3);
    };
    const auto courses = [&](double low, double until, int first) {
        const int rows = std::max(static_cast<int>(std::lround((until - low) / tall)), 1);
        for (int row = 0; row < rows; row++) course(low + (until - low) * row / rows, low + (until - low) * (row + 1) / rows, first + row);
    };
    courses(foot, neck, 0);
    Modeller band = model;
    band.block({x - kNeck - 1.7, -2, neck}, {x + kNeck + 1.7, kFront + 1.5, neck + kBand}, 0.6, stone(PaintBox::kCreamStone, 0.46, neck, 0));
    band.block({x - kNeck - 0.9, -2, neck + kBand}, {x + kNeck + 0.9, kFront + 0.8, neck + kBand + 1.4}, 0.5, stone(PaintBox::kCreamStone, 0.40, neck, 0));
    if (site_.fine) {
        for (const double at : {-5.2, 0.0, 5.2}) band.block({x + at - 1.5, kFront + 0.6, neck + 0.75}, {x + at + 1.5, kFront + 1.85, neck + kBand - 0.75}, 0.3, stone(PaintBox::kMossyStone, 0.62, neck, 0));
    }
    courses(neck + kBand + 1.4, high, 5);
}

// What they keep on the mantel before it. That is higher than the wall, so it is drawn with what rises over that.
void HouseWall::mantel(const Vector& fire) const {
    const HouseRoom::OnMantel what = house_room(site_.room).mantel;
    const double x = right_of(fire.x), y = fire.y - run_.at, z = kMantel + floor();
    Modeller model = at(0.98);
    // From the outside of a small vessel to the bottom of it
    const auto vessel = [&](double place, double wide, double high, const Paint& clay, const Paint& inside) {
        model.ball({x + place, y + 3.6, z + high * 0.42}, {wide, wide * 0.9, high * 0.46}, clay);
        model.rod({{{x + place, y + 3.6, z + high * 0.6}, wide * 0.62}, {{x + place, y + 3.6, z + high}, wide * 0.74}}, clay);
        model.ball({x + place, y + 3.6, z + high}, {wide * 0.56, wide * 0.5, 0.25}, inside);
    };
    const Paint soot = painted(PaintBox::kSoot, Matter::kClay, 0.7, 1);
    if (what == HouseRoom::kPots) {  // The first two that came out right, and one that did not
        vessel(-10.2, 1.7, 3.6, painted(PaintBox::kRust, Matter::kClay, 0.86, 1), soot);
        vessel(-6.2, 1.3, 2.5, painted(PaintBox::kSandStone, Matter::kClay, 0.84, 1), soot);
        vessel(9.8, 1.5, 4.4, painted(PaintBox::kRust, Matter::kClay, 0.74, 1), soot);
    } else if (what == HouseRoom::kMug) {  // and what is left of a candle
        vessel(-9.6, 1.45, 3.4, painted(PaintBox::kDullSteel, Matter::kIron, 0.72, 1), soot);
        model.ball({x + 9.6, y + 3.6, z + 0.3}, {1.9, 1.7, 0.4}, painted(PaintBox::kRust, Matter::kClay, 0.9, 1));
        model.rod({{{x + 9.6, y + 3.6, z + 0.3}, 0.95}, {{x + 9.6, y + 3.6, z + 2.2}, 0.85}}, painted(PaintBox::kCandle, Matter::kBone, 0.95, 1));
    }
    if (what != HouseRoom::kSpoon) return;
    // A cloth, folded once, and the spoon for the kettle
    if (site_.fine) model.block({x - 12.6, y + 1.0, z}, {x - 4.3, y + 5.8, z + 0.6}, 0.35, painted(PaintBox::kWine, Matter::kCloth, 0.87, 1));
    model.block({x - 12.4, y + 1.2, z + (site_.fine ? 0.6 : 0)}, {x - 5.2, y + 5.8, z + 1.2}, 0.35, painted(PaintBox::kWine, Matter::kCloth, 0.99, 1));
    const Modeller::Paint honey = painted(PaintBox::kHoney, Matter::kWood, 0.77, 1);
    model.ball({x - 10.2, y + 4, z + 1.55}, {1.8, 1.05, 0.4}, honey);
    model.rod({{{x - 8.7, y + 3.8, z + 1.55}, 0.4}, {{x - 1.3, y + 2.3, z + 1.55}, 0.32}}, honey);
}

// What these people have hung from the plate
void HouseWall::hang() const {
    constexpr double kBeside = 5;
    const double begins = (run_.is_across() ? site_.walls.x() : site_.walls.y()) + kRim * kTile;
    for (const HouseRoom::Store& store : house_room(site_.room).stores) {
        const double place = begins + store.at;
        if (store.at <= 0 || store.side != run_.side || store.between != run_.between || place < run_.from + kBeside || place > run_.to - kBeside) continue;
        hang_stores(at(1), store.kind, {right_of(place), 2.4, kPlate + 1.4}, dice(place, 54), site_.fine);
    }
}

// It is dark up there, but the light of a hearth reaches the timbers of the roof around it: so much more is left for those that were added since `first`.
void HouseWall::warm(size_t first) const {
    constexpr double kReach = 104, kMore = 0.70, kBegins = 10;
    const double plate = kPlate + site_.walls.base() - floor();  // of the whole room, as its corners are
    for (const Vector& fire : site_.hearths) {
        if (before(fire) <= 0) continue;
        for (size_t i = first; i < to_.size(); i++) {
            Corner& corner = to_[i];
            if ((corner.colour >> 24 & 31) == Matter::kShade) continue;  // That is light (sheen).
            const double x = static_cast<double>(corner.x) - fire.x, y = static_cast<double>(corner.y) - fire.y, z = static_cast<double>(corner.z) - fire.z, above = static_cast<double>(corner.z) - plate;
            const double more = kMore * std::exp(-(x * x + y * y + z * z) / (kReach * kReach)) * std::clamp(above / kBegins, 0.0, 1.0);
            const uint32_t light = corner.colour >> 16 & 0xff, now = static_cast<uint32_t>(std::min(light + 255 * more, 255.0));
            corner.colour = (corner.colour & 0xff00ffffu) | ((now & 254u) | (light & 1u)) << 16;  // Its last digit says something else (find_small_light).
        }
    }
}

void HouseWall::build() const {
    size_t first = to_.size();
    const std::vector<Bay> bays = lay_bays(run_, site_.marks, kRhythm);
    const std::vector<double> places = ends_of(run_, bays);
    constexpr double kCorner = 7;  // The first post may stand in the corner itself.
    std::vector<double> posts;
    for (const double place : places) {
        const bool is_end = place == run_.from || place == run_.to;
        if (!is_end && place - run_.from > kCorner && run_.to - place > kCorner) posts.push_back(place);
    }
    if (site_.kind == kHouseWalls + 1) boards(kSill - 1, kPlate + 1, 5.6, -2.0, 0, places, kOak, 0.9);
    else field(into_corner(run_.from), into_corner(run_.to));
    finish();
    // The sill lies on the crown of the wall below, and its edge is worn.
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, 2.7}, {kSill - 0.7, 2.9}, {kSill, 2.3}, {kSill, -2}}, places, wood(kOak, 1, Modeller::kAlongFirst));
    for (const double place : posts) post(place);
    const int onward = right_of(1) > 0 ? 1 : -1;
    for (const auto& [end, meets_there, way] : {std::tuple{run_.from, run_.begins, onward}, {run_.to, run_.ends, -onward}}) {
        if (meets_there == 0) continue;
        corner(end, 2 * kPost - 0.8, kSill - 0.4, kPlate + 0.6, wood(kOak, 1, Modeller::kAlongSecond), [](double) { return 2.0; });
        brace(end + (end == run_.from ? 1 : -1) * (meets_there > 0 ? kPost + 1.6 : kPost - 2.2), way);
    }
    // One post in two has a pair of them.
    for (size_t i = 0; i < posts.size(); i++) {
        const double before = i > 0 ? posts[i - 1] : run_.from, after = i + 1 < posts.size() ? posts[i + 1] : run_.to;
        if (dice(posts[i], 33) > 0.5) continue;
        if (posts[i] - before > 24) brace(posts[i], -onward);
        if (after - posts[i] > 24) brace(posts[i], onward);
    }
    roof(posts, places);
    moulding({{kPlate, -2}, {kPlate, 2.6}, {kPlate + 0.8, 3.4}, {kRoof - 0.9, 3.7}, {kRoof, 2.9}, {kRoof + 0.2, -1}}, places, wood(kOak, 1.02, Modeller::kAlongFirst));
    for (const Vector& fire : site_.hearths) {
        if (!hearth_near(fire.x, 1)) continue;
        warm(first);
        chimney(fire);
        mantel(fire);
        first = to_.size();
    }
    purlin(places);
    hang();
    warm(first);
}

// Whoever stands in a house has walls on all four sides. From above one looks into it over that in the south.
std::vector<Run> runs_of(const StoreySite& site) { return site.walls.is_around() ? find_runs_around(site.walls) : site.runs; }

UpperStorey::Stand stands(const StoreySite& site) {
    UpperStorey::Stand stand{runs_of(site), {}, {}};
    // An eye behind one of them sees nothing of that, not even a post in its corner.
    for (size_t i = 0; i < stand.runs.size() && site.walls.is_around(); i++) stand.of_part.push_back(i);
    return stand;
}

// One wall after the other
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const std::vector<Run> runs = runs_of(site);
    const size_t at = static_cast<size_t>(part);
    if (at < runs.size()) HouseWall(site, runs[at], to).build();
    return at + 1 < runs.size();
}

// The sill goes down along the ends of the walls.
void edges(const StoreySite& site, std::vector<Corner>& to) {
    Modeller::Paint oak = painted(kOak, Matter::kWood, 1.25 * kOfOak, 1);
    oak.fibres = Modeller::kAlongSecond;
    edge_with_beams(site, oak, to);
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.closes = true;
    hall.stands = stands;
    hall.raise = raise;
    hall.edges = edges;
    hall.back = {0.012f, 0.007f, 0.004f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_houses() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

}  // namespace beyond
