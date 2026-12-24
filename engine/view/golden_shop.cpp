// The house of the jeweller (houses.h). Blue cloth with small stars is stretched over a frame of golden beams, like the curtain of a stage: two
// posts with a chequered strip between them, a beam below that, and at its ends two arms that swing out and end in a scroll. The way in lies
// between two pairs of horns with golden bands, and its walls are woven of golden reed.
#include <algorithm>
#include <cmath>
#include <vector>

#include "view/houses.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knot = Modeller::Knot;
using Box = PaintBox;
constexpr double kEaves = House::kWall, kDoorWide = 16;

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

}  // namespace

void add_stage(Modeller& to, const House& house, const Props::Roof& roof) { StageMaker(to, house, roof).make(); }

// Two horns on each side of the way in, one above the other. Their tips are of gold, and the lower one curls up at its foot.
void add_horns(Modeller& to, const House& house) {
    if (house.door < 0) return;
    const double line = house.deep() - 2.4;
    const auto add_band = [&](const Vector& from, const Vector& till, double thick) {
        const Vector way = till - from;
        to.rod({{from, 0.6}, {from + way * 0.08, thick}, {till - way * 0.08, thick}, {till, 0.6}}, kBeam);
    };
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double out, double before, double high) { return Vector{house.door + (side < 0 ? 0 : kDoorWide) + side * out, line + before, high}; };
        to.rod({{at(0.8, 2.2, 25), 2.5}, {at(4.0, 3.2, 21.6), 2.4}, {at(6.0, 4.0, 18), 2.1}, {at(6.4, 4.5, 14.6), 1.6}, {at(5.2, 4.8, 11.8), 0.7}}, kHorn);
        add_band(at(5.8, 3.9, 18.8), at(6.2, 4.2, 17.2), 2.4);
        to.rod({{at(1.6, 3.6, 17.2), 0.6}, {at(1.8, 4.0, 14), 1.7}, {at(2.6, 4.6, 10), 2.2}, {at(4.4, 5.6, 6), 2.4}, {at(6.0, 6.6, 3.2), 2.3}, {at(5.0, 7.6, 1.4), 1.9}, {at(2.6, 8.0, 1.5), 1.4}}, kHorn);
        add_band(at(2.1, 4.3, 12.2), at(2.5, 4.6, 10.6), 2.35);
        to.ball(at(2.2, 8.1, 1.7), {1.5, 1.3, 1.4}, kBeam);
    }
}

}  // namespace beyond
