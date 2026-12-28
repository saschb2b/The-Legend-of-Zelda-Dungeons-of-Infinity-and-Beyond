// The house of the jeweller (houses.h). Blue cloth with small stars is stretched over a frame of golden beams, like the curtain of a stage: two
// posts with a chequered strip between them, a beam below that, and at its ends two arms that swing out and end in a scroll. Below that its front
// is dark: columns of old gold, round windows in rings of iron as violet as slate, and heavy curtains of the same colour beside the way in.
#include <algorithm>
#include <cmath>
#include <vector>

#include "view/house_door.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knot = Modeller::Knot;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kEaves = House::kWall;

const Paint kBeam = painted(Box::kGold, Matter::kGold, 0.74, 0.85), kHorn = painted(Box::kPaleIron, Matter::kBone, 0.95, 0.8);

class StageMaker {
public:
    StageMaker(Modeller& to, const House& house, const Props::Roof& roof) : to_(to), house_(house), roof_(roof), middle_(house.wide() / 2), top_(roof.corner(false, false, 1)), low_(roof.corner(false, true, 1)) {}
    void make() {
        add_stars();
        add_strip();
        add_beams();
        add_arms();
        add_scrolls();
    }

private:
    // A place on the cloth, or so far over it
    Vector on_cloth(double x, double y, double over = 0) const { return {x, y, kEaves + std::max(roof_.rise(x, y), 0.0) + over}; }
    // The same on the other side of the house
    double other(double x) const { return 2 * middle_ - x; }
    void add_beam(const std::vector<Vector>& along, double thick, const Paint& paint) {
        std::vector<Knot> knots;
        for (const Vector& at : along) knots.push_back({at, thick});
        to_.rod(knots, paint);
    }
    void add_strip();
    void add_beams();
    void add_arms();
    void add_stars();
    void add_scrolls();

    Modeller& to_;
    const House& house_;
    const Props::Roof& roof_;
    const double middle_;
    const Props::Roof::Place top_, low_;  // the corners of what is level, in the west
};

// Two rows of glazed tiles between the posts
void StageMaker::add_strip() {
    const double left = top_.x + 4.2, right = other(left), back = top_.y + 1.8, front = low_.y - 4.0, z = top_.z + kEaves;
    const int columns = std::max(static_cast<int>(std::lround((right - left) / 4)), 2);
    to_.block({left - 0.8, back - 0.8, z - 0.5}, {right + 0.8, front + 0.8, z + 0.5}, 0.3, painted(Box::kNight, Matter::kStone, 0.8));
    for (int i = 0; i < 2 * columns; i++) {
        const int column = i % columns, row = i / columns;
        const double wide = (right - left) / columns, deep = (front - back) / 2;
        to_.block({left + column * wide + 0.12, back + row * deep + 0.12, z}, {left + (column + 1) * wide - 0.12, back + (row + 1) * deep - 0.12, z + 0.95}, 0.35,
                  painted((column + row) % 2 ? Box::kPaleIron : Box::kIron, Matter::kGlaze, 0.74));
    }
}

void StageMaker::add_beams() {
    const double z = kEaves + top_.z, post = top_.x + 1.9;
    add_beam({on_cloth(top_.x - 6.5, top_.y, 0.6), {top_.x, top_.y, z + 0.9}, {other(top_.x), top_.y, z + 0.9}, on_cloth(other(top_.x - 6.5), top_.y, 0.6)}, 1.5, kBeam);
    for (const double x : {post, other(post)}) {
        to_.block({x - 1.9, top_.y - 1, z - 0.5}, {x + 1.9, low_.y + 0.4, z + 2.6}, 0.9, kBeam);
        to_.block({x - 2.7, low_.y - 3.6, z - 0.5}, {x + 2.7, low_.y + 1.0, z + 3.3}, 1.1, kBeam);
    }
    // The one in the front has notches like the rim.
    const double left = post + 2.7, right = other(left);
    const int pieces = std::max(static_cast<int>(std::lround((right - left) / 8)), 1);
    for (int i = 0; i < pieces; i++) {
        const double from = left + (right - left) * i / pieces, till = left + (right - left) * (i + 1) / pieces;
        to_.block({from + 0.15, low_.y - 3.0, z - 0.5}, {till - 0.15, low_.y + 0.6, z + 2.4}, 0.9, painted(Box::kGold, Matter::kGold, i % 2 ? 0.63 : 0.76, 0.85));
    }
}

// From the ends of that beam they swing out over the corner of the roof and back again.
void StageMaker::add_arms() {
    const double deep = roof_.front - low_.y;
    const Dot kWay[] = {{0.6, 0}, {-2.4, 0.12}, {-5.4, 0.25}, {-7.0, 0.36}, {-6.8, 0.45}, {-4.8, 0.52}, {-3.6, 0.59}, {-3.6, 0.65}};
    for (const bool east : {false, true}) {
        std::vector<Knot> arm;
        for (const Dot& dot : kWay) {
            const double x = top_.x + dot.x, y = low_.y + deep * dot.y;
            arm.push_back({on_cloth(east ? other(x) : x, y, 0.7), 1.9});
        }
        to_.rod(arm, kBeam);
        const Vector end = arm.back().at;
        to_.ball({end.x + (east ? 0.8 : -0.8), end.y + 0.4, end.z + 0.6}, {2.7, 2.4, 2.0}, kBeam);
        to_.ball({end.x + (east ? 0.8 : -0.8), end.y + 0.7, end.z + 2.2}, {1.0, 0.9, 0.7}, painted(Box::kDullGold, Matter::kGold, 0.8));
    }
}

// The posts of the frame end in a scroll on both sides. From below, the beam in the front grows up to meet them.
void StageMaker::add_scrolls() {
    constexpr double kMiddle = 2.8;  // of the rim
    const double at = roof_.front - 15.5;
    for (const bool east : {false, true}) {
        const auto x = [&](double in) { return east ? other(in) : in; };
        to_.rod({{{x(kMiddle + 7.6), at + 2.6, kEaves + roof_.rise(kMiddle + 7.6, at + 2.6) + 0.8}, 0.6}, {{x(kMiddle + 3.8), at + 4.4, kEaves + 3.6}, 1.7}, {{x(kMiddle + 0.4), at + 7.4, kEaves + 3.6}, 2.6}, {{x(kMiddle + 0.4), roof_.front - 5, kEaves + 2.6}, 2.4}}, kBeam);
        to_.ball({x(kMiddle + 1.6), at - 0.2, kEaves + 3.4}, {3.9, 3.0, 2.2}, kBeam);
        to_.ball({x(kMiddle + 1.9), at + 0.1, kEaves + 5.4}, {1.5, 1.2, 0.8}, painted(Box::kDullGold, Matter::kGold, 0.75));
    }
}

// Sewn onto the cloth of the front, of gold and of silver by turns
void StageMaker::add_stars() {
    const double from = low_.y + 1.5, till = roof_.front - Props::Roof::kFoot - 1.5;
    constexpr int kRows = 4;
    for (int row = 0; row < kRows; row++) {
        const double y = from + (till - from) * (row + 0.5) / kRows;
        for (double x = (row % 2 ? 4.0 : 0.0) + 8; x < house_.wide() - 7; x += 8) {
            if (std::min(x, other(x)) < roof_.corner(false, true, (roof_.front - y - Props::Roof::kFoot) / (roof_.front - low_.y - Props::Roof::kFoot)).x + 1.5) continue;
            const Vector at = on_cloth(x, y, 0.1);
            const double steep = std::atan2(roof_.rise(x, y - 0.5) - roof_.rise(x, y + 0.5), 1.0);
            const Modeller lying = to_.laid(at, {0, std::cos(steep), -std::sin(steep)}, {0, std::sin(steep), std::cos(steep)});
            const bool golden = (static_cast<int>(x / 4) + row) % 3 == 0;
            Modeller star = lying;
            star.rock({{0, -1.15}, {0.35, -0.35}, {1.15, 0}, {0.35, 0.35}, {0, 1.15}, {-0.35, 0.35}, {-1.15, 0}, {-0.35, -0.35}}, {0, 0, 0.55}, 0, 0.05, golden ? kBeam : painted(Box::kPaleIron, Matter::kSteel));
        }
    }
}

// --- Its front -------------------------------------------------------------------------------------------------------

Paint iron(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light, 0.8); }
Paint cloth(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kCloth, light, 0.8); }
Paint black(double light = 1) { return painted(Box::kBlack, Matter::kVarnish, light, 0.9); }
const Paint kOldGold = painted(Box::kGold, Matter::kGold, 0.58, 0.8), kSlate = painted(Box::kSlateViolet, Matter::kBone, 0.8, 0.8), kPaleSlate = painted(Box::kPaleSlateViolet, Matter::kBone, 0.8, 0.8);

class ShopFront {
public:
    ShopFront(Modeller& to, const House& house) : to_(to), house_(house), line_(house.deep() - 2.4), wall_(to.upright({0, line_, 0})) {}
    void make();

private:
    // Something that lies in the wall and stands out of it. All of these count from its foot upwards.
    void put(double left, double low, double right, double high, double out, const Paint& paint, double round = 0.4) { wall_.block({left, -high, -0.6}, {right, -low, out}, round, paint); }
    void add_corner(bool east);
    void add_window(double x, double sleeps);
    void add_curtain(bool east);

    Modeller& to_;
    const House& house_;
    const double line_;
    Modeller wall_;
};

// A bent post, in a shoe that lies along the wall
void ShopFront::add_corner(bool east) {
    const auto at = [&](double in, double before, double high) { return Vector{east ? house_.wide() - in : in, line_ + before, high}; };
    to_.rod({{at(1.8, 1.0, 27), 1.8}, {at(3.4, 1.2, 22.5), 1.9}, {at(5.2, 1.5, 17.6), 1.9}, {at(5.4, 1.7, 13), 1.8}, {at(3.8, 2.0, 8.8), 1.7}, {at(1.8, 2.2, 6), 1.5}}, kOldGold);
    to_.rod({{at(0.8, 2.0, 8.4), 0.8}, {at(0.6, 2.4, 5.4), 1.4}, {at(2.2, 2.8, 3), 1.7}, {at(5, 2.6, 1.7), 1.6}, {at(8, 2.0, 1.5), 1.1}}, kSlate);
    to_.rod({{at(0.9, 3.7, 5.8), 0.4}, {at(2.4, 4.2, 3.8), 0.5}, {at(4.8, 4.0, 2.6), 0.4}}, kPaleSlate);
}

// Behind the black glass there is a golden bowl in a basket, and on the last evening of the year a lamp behind that. The ring around it is put together from pieces, and stands between two columns.
void ShopFront::add_window(double x, double sleeps) {
    constexpr double kHigh = 13.4, kAcross = 6.3, kUp = 8.3;
    const int dots = to_.is_fine() ? 24 : 12;
    for (const double side : {-1.0, 1.0}) {
        const double at = x + side * 10.6;
        to_.turned(at, line_ + 0.2, {{3.1, 4}, {3.2, 5}, {2.6, 6.4}, {1.6, 9}, {1.25, 13}, {1.3, 17.4}, {1.8, 20.6}, {2.4, 22}, {2.5, 26}}, kOldGold, 0.8);
        put(at - 3.5, 1.4, at + 3.5, 2.8, 1.5, kOldGold);
    }
    const Dot middle{x, -kHigh};
    wall_.plate(oval(middle, 8.6, 10.6, dots), middle, -0.4, 0.5, 0.3, black(0.7));
    wall_.plate(oval(middle, 5.4, 7.2, dots), middle, 0.2, 0.8, 0.1, house_.glow == House::kBright ? of_window(painted(Box::kDimGlow, Matter::kFire, 0.9, 1), sleeps) : painted(Box::kBlack, Matter::kGlass, 0.8));
    wall_.rod({{{x - 3.6, -17.4, 1.0}, 0.45}, {{x - 3.8, -13.6, 1.1}, 0.65}, {{x - 2.4, -10.2, 1.2}, 0.7}, {{x, -9, 1.3}, 0.75}, {{x + 2.4, -10.2, 1.2}, 0.7}, {{x + 3.8, -13.6, 1.1}, 0.65}, {{x + 3.6, -17.4, 1.0}, 0.45}}, iron(Box::kDarkIron, 0.7));
    wall_.rod({{{x - 2.3, -14.2, 1.4}, 0.5}, {{x - 1.4, -12.2, 1.6}, 0.75}, {{x, -11.5, 1.7}, 0.85}, {{x + 1.4, -12.2, 1.6}, 0.75}, {{x + 2.3, -14.2, 1.4}, 0.5}}, kBeam);
    wall_.cord(oval(middle, kAcross, kUp, dots), 1.2, 1.75, kSlate);
    // Light lies on each of its pieces, and not on the joints between them.
    constexpr int kPieces = 8;
    for (int i = 0; i < kPieces; i++) {
        std::vector<Knot> light;
        for (int k = 0; k < 4; k++) {
            const double angle = (i + 0.62 + 0.76 * k / 3) * 2 * kPi / kPieces;
            light.push_back({{x + std::cos(angle) * kAcross, -kHigh + std::sin(angle) * kUp, 2.5}, 0.72});
        }
        wall_.rod(light, kPaleSlate);
    }
}

// Cloth that hangs in folds and is turned a little around itself. Light lies on its folds, and between them it is nearly black. On the ground it
// ends in a roll that turns to the door, no higher than one's ankles, because one walks past it.
void ShopFront::add_curtain(bool east) {
    constexpr double kWide = 7.9, kHigh = 26, kFold = 4, kSlant = 0.21;
    const double inner = HouseDoor::left(house_.door, to_) + (east ? HouseDoor::wide(to_) : 0), way = east ? 1 : -1;  // from the door outwards
    const auto at = [&](double out, double before, double high) { return Vector{inner + way * (out + 0.1), line_ + before, high}; };
    // So far before the wall it hangs: more where a fold is, and at its foot
    const auto hang = [&](double fold, double below, double over) {
        const double high = kHigh - (kHigh - 1.2) * below, slant = (kHigh - high) * kSlant;
        const double out = std::clamp(fold * kFold + slant, 0.0, kWide), round = std::sin(kPi * std::clamp(out / kWide, 0.0, 1.0));
        const double foot = std::max(below - 0.72, 0.0) / 0.28, ridge = 0.5 - 0.5 * std::cos(2 * kPi * fold);
        return at(out, 1.0 + 2.0 * std::sqrt(std::max(round, 0.0)) + 1.5 * ridge + 2.2 * foot * foot + over, high);
    };
    const int across_by = to_.is_fine() ? 4 : 2, rows = to_.is_fine() ? 10 : 4;
    for (int fold = -2; fold < 2; fold++) {
        for (const bool bright : {false, true}) {
            // The valley between two folds, and then the fold
            const double from = fold + (bright ? 0.22 : -0.22), till = fold + (bright ? 0.78 : 0.22);
            to_.surface(across_by, rows, bright ? cloth(Box::kSlateViolet, 0.74) : cloth(Box::kDarkIron, 0.34), [&](double across, double below) {
                return hang(from + (till - from) * (east ? across : 1 - across), below, 0);
            });
        }
        const auto line = [&](double fold_at, double from, double till, double thick, const Paint& paint) {
            std::vector<Knot> knots;
            for (int i = 0; i <= 4; i++) {
                const double below = from + (till - from) * i / 4, out = (fold + fold_at) * kFold + (kHigh - 1.2) * below * kSlant;
                if (out > 0.4 && out < kWide - 0.4) knots.push_back({hang(fold + fold_at, below, 0.2), thick});
            }
            to_.rod(knots, paint);
        };
        line(0.5, 0, 0.92, 0.6, cloth(Box::kPaleSlateViolet, 0.9));
        if (fold == 0) line(0.36, 0.06, 0.2, 0.35, kBeam);
        if (fold == -1) line(0.36, 0.64, 0.8, 0.35, kBeam);
    }
    if (AllAround::is_on()) {
        // The jeweller has wound a fine chain twice around each curtain. A knot and a gold drop hold the ends.
        const Paint gold = painted(Box::kDullGold, Matter::kGold);
        for (const double raise : {0.0, 0.76}) {
            to_.surface(8, 1, gold, [&](double along, double down) {
                const double across = east ? along : 1 - along, pull = std::sin(kPi * across);
                return at(kWide * across, 1.94 + 3.08 * std::sqrt(pull), 14.06 - 1.54 * pull + raise - 0.41 * down);
            });
        }
        to_.mantle(6, 3, gold, [&](double around, double up) {
            constexpr Modeller::Ring kDrop[] = {{0.79, 9.24}, {0.48, 11.32}, {0.87, 12.26}, {0.21, 13.44}};
            const auto part = kDrop[std::lround(3 * up)];
            return at(5.76 + part.radius * std::sin(kPi * 2 * around), 4.6 + part.radius * std::cos(kPi * 2 * around), part.z);
        });
    }
    to_.rod({{at(5.2, 4.6, 4.6), 1.4}, {at(6.4, 5.4, 3), 1.8}, {at(6.2, 6.9, 2), 1.8}, {at(4.6, 7.8, 1.8), 1.8}, {at(2.8, 7.3, 1.8), 1.7}, {at(2.2, 5.9, 2), 1.5}, {at(2.7, 5.0, 2.2), 1.0}}, cloth(Box::kSlateViolet, 0.74));
    to_.rod({{at(6.2, 6.0, 4.3), 0.45}, {at(6, 7.4, 3.5), 0.55}, {at(4.5, 8.4, 3.2), 0.6}, {at(2.9, 7.8, 3.2), 0.5}, {at(2.3, 6.4, 3.3), 0.35}}, cloth(Box::kPaleSlateViolet, 0.9));
    to_.rod({{at(5.4, 8.9, 3), 0.4}, {at(4.2, 9.1, 2.9), 0.45}}, kBeam);
}

void ShopFront::make() {
    // Dark boards, on a sill of iron
    const int boards = to_.is_fine() ? static_cast<int>(house_.wide() / 6) : 0;
    for (int i = 0; i < boards; i++) {
        const double left = 2.4 + i * (house_.wide() - 4.8) / boards, right = 2.4 + (i + 1) * (house_.wide() - 4.8) / boards;
        if (house_.door < 0 || right < HouseDoor::left(house_.door, to_) || left > HouseDoor::left(house_.door, to_) + HouseDoor::wide(to_)) put(left + 0.1, 3, right - 0.1, kEaves, 0.3, black(i % 2 ? 0.9 : 1), 0.2);
    }
    const bool closed = house_.door < 0;
    put(2.4, 2.6, closed ? house_.wide() - 2.4 : HouseDoor::left(house_.door, to_), 4.2, 1.3, iron(Box::kDarkIron, 0.7));
    if (!closed) put(HouseDoor::left(house_.door, to_) + HouseDoor::wide(to_), 2.6, house_.wide() - 2.4, 4.2, 1.3, iron(Box::kDarkIron, 0.7));
    for (size_t i = 0; i < house_.windows.size(); i++) add_window(house_.windows[i], house_.sleeps(i));
    for (const bool east : {false, true}) add_corner(east);
    if (closed) return;
    if (!AllAround::is_on()) {
        for (const double x : {house_.door + 0.1, house_.door + HouseDoor::wide(to_) - 0.1}) put(x - 0.8, 0, x + 0.8, 21, 1.2, black());
    }
    for (const bool east : {false, true}) add_curtain(east);
}

}  // namespace

void add_stage(Modeller& to, const House& house, const Props::Roof& roof) { StageMaker(to, house, roof).make(); }

void add_golden_front(Modeller& to, const House& house) { ShopFront(to, house).make(); }

// Planks of gold below a round rim of iron. Points of iron grow up between them, and a knocker hangs over a heart.
void add_golden_leaf(Modeller& leaf, const Modeller::Paint& heart) {
    constexpr double kMiddle = HouseDoor::kMiddle, kPlank = 2.5, kHigh = HouseDoor::kGoldHigh;
    constexpr double kHalf = HouseDoor::kHalf, kStep = HouseDoor::kGoldStep;
    Outline rim{{kMiddle - kHalf, 0}};
    for (int i = 0; i <= HouseDoor::kGoldSpans; i++) rim.push_back({kMiddle - kHalf + i * kStep, -HouseDoor::gold_top(i * kStep - kHalf, kHalf, kHigh)});
    rim.push_back({kMiddle + kHalf, 0});
    if (!AllAround::is_on()) leaf.block({0, -19.6, -1.8}, {16, -0.4, -1}, 0.1, black(0.6));
    const double joint = 0.1 / leaf.space().right.x;
    leaf.plate(rim, {kMiddle, -9}, -1.2, -0.3, 0.4, kSlate);
    for (int i = 0; i < 5; i++) {
        const double left = kMiddle + (i - 2.5) * kPlank, high = HouseDoor::gold_top(std::max(std::fabs(left - kMiddle), std::fabs(left + kPlank - kMiddle)), 6.5, kHigh - 1.4);
        leaf.block({left + joint, -high, -0.8}, {left + kPlank - joint, -0.5, i % 2 ? 0.05 : 0.2}, 0.45, painted(i % 2 ? Box::kDullGold : Box::kGold, Matter::kVarnish, i % 2 ? 0.78 : 0.68));
    }
    for (const double at : {-1.5, -0.5, 0.5, 1.5}) {
        const double x = kMiddle + at * kPlank;
        leaf.plate({{x - 0.9, -0.4}, {x, at * at > 1 ? -5.6 : -7.4}, {x + 0.9, -0.4}}, {x, -2}, 0.1, 0.5, 0.2, kSlate);
    }
    leaf.plate(softened({{kMiddle, -7.8}, {4.4, -11.6}, {4.4, -14.4}, {6.2, -15.6}, {kMiddle, -14}, {9.8, -15.6}, {11.6, -14.4}, {11.6, -11.6}}), {kMiddle, -11.6}, 0, 0.6, 0.1, heart);
    if (heart.light == 0) leaf.gleam({kMiddle, -10.86, 0.65}, {2.35, 0, 0}, {0, 2.45, 0}, painted(Box::kHoney, Matter::kShade, AllAround::is_on() ? 0.41 : 0.09));
    leaf.ball({kMiddle, -12.2, 0.8}, {1.7, 2.1, 0.9}, kSlate);
    leaf.ball({kMiddle - 0.2, -12.9, 1.5}, {0.8, 0.9, 0.4}, kPaleSlate);
    leaf.ball({kMiddle, -15, 0.7}, {0.9, 0.8, 0.6}, kBeam);
    for (const double y : {-12.8, -4.8}) {
        for (const double x : {0.0, 13.6}) leaf.block({x, y - 0.9, -0.4}, {x + 2.4, y + 0.9, 0.8}, 0.4, kPaleSlate);
    }
}

}  // namespace beyond
