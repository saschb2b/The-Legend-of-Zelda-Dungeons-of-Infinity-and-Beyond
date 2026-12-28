// What grows and lies on the ground of the forest: long grass in patches that come and go, thick below the trees and thin where one walks; ferns, moss
// and wet leaves around the trunks; and along the way, which nobody has laid, blades that lean over it here and are trodden down there.
//
// Nothing here follows the tiles. The game has its tufts in rows and the edges of its way in straight lines, so all of that lies a little beside them
// (Woodland), and what the game has painted only says how much there is.
#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/forest_trees.h"
#include "view/meadow_builder.h"
#include "view/own_chance.h"
#include "view/wood.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;

double smooth(double from, double to, double x) {
    const double part = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

}  // namespace

// Whether that is grass, and so many pixels further away from the way as well
bool MeadowBuilder::is_lawn(double x, double y, double more) const {
    const int column = static_cast<int>(std::floor((x - props_.x) / kTile)), row = static_cast<int>(std::floor((y - props_.y) / kTile));
    if (row < 0 || row >= rows_ || column < -kBeside || column >= props_.width + kBeside) return false;
    const Ground& here = ground(column, row);
    if (!here.free || here.lower || (!here.grass && !line_of(here.grows) && here.matter != Matter::kEarth)) return false;
    return land_->at(x - props_.x, y - props_.y).lawn > static_cast<float>(more);
}

// Whether a trunk or one of its roots is there
bool MeadowBuilder::is_in_tree(double x, double y) const {
    constexpr double kFar = 28, kLow = 0.3;
    if (is_in_trunk(x, y, false)) return true;
    return std::any_of(props_.trunks.begin(), props_.trunks.end(), [&](const Props::Trunk& trunk) {
        const double across = x - trunk.x, down = y - trunk.y;
        return !trunk.lower && std::fabs(across) < kFar && std::fabs(down) < kFar && wood_over(trunk.wood, trunk.turned, across, down) > kLow;
    });
}

// Whether something can lie there at all
bool MeadowBuilder::is_open(double x, double y) const {
    const int column = static_cast<int>(std::floor((x - props_.x) / kTile)), row = static_cast<int>(std::floor((y - props_.y) / kTile));
    if (row < 0 || row >= props_.height || column < -kBeside || column >= props_.width + kBeside) return false;
    const Ground& here = ground(column, row);
    return here.free && !here.lower && !is_in_tree(x, y);
}

// From 0 to 1, in patches about so large
double MeadowBuilder::patch_at(double x, double y, double size, double from, double to) const {
    constexpr double kLargest = 32;  // of the noise's own patches
    return smooth(from, to, patches_.at(std::fmod(std::fabs(x) * kLargest / size, 256), std::fmod(std::fabs(y) * kLargest / size, 256)));
}

void MeadowBuilder::grow_wood(int column, int row) {
    const Ground& here = ground(column, row);
    if (here.lower || here.shut) return;
    const double left = props_.x + column * kTile, top = props_.y + row * kTile;
    const bool beside = column < 0 || column >= props_.width, beyond = row >= props_.height;
    const double there = beyond ? 1 - smooth(0, rows_ - props_.height, row - props_.height + 0.5) : 1;
    planter_.go_to(Meadow::kOnUpper, 0, to_path_[index(column, row)] < 1.5 * kTile);
    if (!beside && !beyond) grow_verge(left, top);

    constexpr int kAcross = 3;
    for (int i = 0; i < kAcross * kAcross; i++) {
        const double from_x = left + i % kAcross * kTile / double{kAcross}, from_y = top + i / kAcross * kTile / double{kAcross};
        const Own place(from_x, from_y);
        const double x = from_x + place(0) * kTile / kAcross, y = from_y + place(1) * kTile / kAcross;
        if (!is_lawn(x, y, 0.8) || is_in_tree(x, y)) continue;
        const double wild = 1 - smooth(5, 24, between_tiles(to_shut_, x, y)), used = 1 - smooth(4, 17, between_tiles(to_path_, x, y));
        const double thick = patch_at(x, y, 46, 0.46, 0.66), much = std::max(wild * (0.45 + 0.55 * thick), 0.86 * thick) * (1 - 0.72 * used) * there;
        // Where hardly any grass is, small mats lie in the turf.
        const double bare = (1 - thick) * (1 - wild) * (1 - used), highest = highest_at(x, y, false);
        const double mats = std::max(patch_at(x + 310, y + 70, 40, 0.57, 0.66), 0.8 * bare * patch_at(x + 150, y + 210, 22, 0.50, 0.60)) * (1 - used) * smooth(2, 7, land_->at(x - props_.x, y - props_.y).lawn);
        if (place(15) < 0.36 * mats * there) add_low(x, y, MeadowCard::kMat, place.between(16, 4.8, 7.6));
        if (place(17) < 0.70 * mats) continue;
        if (place(9) < 0.80 * much) {
            constexpr double kLeast = 1.9;
            const double high = std::min(2.0 + 2.2 * much * place(2) + 2.0 * thick * place(3) + wild * wild * place.between(5, 0.8, 4.6), highest);
            if (high < kLeast) continue;
            planter_.add_blades(x, y, high, 1 - 0.34 * wild);
            if (place(6) < 0.34 * much && high < highest) planter_.add_blade(x + (place(7) - 0.5) * 4, y + 0.6, high * place.between(8, 1.25, 1.9) + 0.6, (place(10) - 0.5) * 7, 0.8);
        } else if (place(11) < 0.030 * thick * (1 - used) * there) {
            planter_.add_tuft(x, y, place.between(12, 2.0, 3.8), 5 + static_cast<int>(3 * place(13)), std::min(place.between(14, 5.5, 10.5), highest + 1));
        } else if (used < 0.6 && place(11) > 1 - 0.36 * there * patch_at(x + 90, y + 40, 40, 0.70, 0.76)) {
            planter_.add_clover(x, y);
        }
    }

    if (beyond) return;

    // What the game has painted there itself. Its tufts stand side by side in rows, these around the same place.
    const Own own(left, top);
    if ((here.grows == kGrowsLeft || here.grows == kGrowsRight) && own(23) < 0.80) {
        const double x = left + 4 + (own(24) - 0.5) * 13, y = top + 6 + (own(25) - 0.5) * 14;
        if (is_lawn(x, y, 1) && !is_in_tree(x, y)) {
            planter_.add_tuft(x, y, own.between(26, 2.4, 4.6), 5 + static_cast<int>(3 * own(27)), std::min(own.between(28, 5.0, 10.0), highest_at(x, y, false) + 1));
            if (own(29) < 0.5) planter_.add_tuft(x + own.between(30, 3, 6) * (own(31) < 0.5 ? -1 : 1), y + own.between(32, -1.5, 3), 2.0, 4, own.between(33, 3.0, 5.0));
        }
    }
    if (here.grows == kGrowsFlower) {
        const double middle = beside ? kTile - 4.5 : 4.5, kind = own(20);
        planter_.add_tuft(left + middle - 0.5, top + 7, 3.4, 5, 5);
        planter_.add_flower(left + middle, top + 7.6, 8.6, kind);
        if (own(21) > 0.4 && !beside) planter_.add_flower(left + 9.5, top + 5 + 5 * own(22), 6, kind);
    }
    lay_litter(column, row);
}

// Broad leaves or small round ones that grow close to the ground
void MeadowBuilder::add_low(double x, double y, MeadowCard::Fallen kind, double wide) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kLying;
    card.count = kind;
    card.x = x;
    card.y = y;
    card.wide = std::min(wide, MeadowCard::kWidest);
    card.high = card.wide * own.between(191, 1.7, 2.0);
    card.number = own(192);
    card.hue = own(193);
    card.light = own.between(194, 0.85, 1.0);
    planter_.add(card);
}

// A wet leaf, or now and then a thin twig
void MeadowBuilder::lay_fallen(double x, double y) {
    constexpr double kGreen = 0.70, kBrown = 0.40;  // from there on a leaf is green, and up to here brown (meadow_shaders.h)
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kLying;
    card.count = own(180) < 0.09 ? MeadowCard::kTwig : MeadowCard::kLeaf;
    card.x = x;
    card.y = y;
    card.wide = card.count == MeadowCard::kTwig ? own.between(181, 1.0, 1.5) : own.between(181, 0.8, 1.35);
    card.high = card.wide * (card.count == MeadowCard::kTwig ? 4 : 2.6);
    card.number = own(182);
    card.hue = own(184) < 0.50 ? own.between(183, kGreen, 1) : own(184) < 0.86 ? own.between(183, 0, kBrown) : own.between(183, kBrown, kGreen);
    card.light = own.between(185, 0.62, 0.92);
    planter_.add(card);
}

// Leaves and twigs, most of them where one does not walk, and a few stones that feet have pushed to the side of the way
void MeadowBuilder::lay_litter(int column, int row) {
    const double left = props_.x + column * kTile, top = props_.y + row * kTile;
    const Own own(left + 1, top + 1);
    const double x = left + own(0) * kTile, y = top + own(1) * kTile;
    if (!is_open(x, y)) return;
    const bool lawn = is_lawn(x, y, 0);
    const double wild = 1 - smooth(6, 40, between_tiles(to_shut_, x, y)), heaps = patch_at(x + 30, y + 130, 34, 0.45, 0.70);
    const int leaves = own(2) < (lawn ? 0.05 + 0.40 * wild * (0.3 + 0.7 * heaps) : 0.055 + 0.10 * heaps) ? 1 + static_cast<int>(2.4 * own(3) * (lawn ? wild * heaps : 0.5)) : 0;
    for (int i = 0; i < leaves; i++) {
        const double there_x = x + i * own.between(4 + i, -4, 4), there_y = y + i * own.between(8 + i, -2.5, 2.5);
        if (is_open(there_x, there_y)) lay_fallen(there_x, there_y);
    }
    if (!lawn && own(12) < 0.045) planter_.add_pebble(x, y, own.between(13, 0.6, 1.3), own(14) < 0.6 ? Planter::kOchre : Planter::kGrey);
}

// Where the way ends: thick grass that leans over it, then again nothing but trodden turf, and stones in between.
void MeadowBuilder::grow_verge(double left, double top) {
    constexpr int kTries = 15;
    constexpr double kOnMud = -1.4, kFarthest = 5;
    if (std::fabs(land_->at(left + kTile / 2.0 - props_.x, top + kTile / 2.0 - props_.y).lawn) > kFarthest + kTile) return;
    for (int i = 0; i < kTries; i++) {
        const Own own(left + i / 2.0, top + 3);
        const double x = left + own(30) * kTile, y = top + own(31) * kTile;
        const GroundForm::Land::Point there = land_->at(x - props_.x, y - props_.y);
        if (there.lawn < kOnMud || there.lawn > kFarthest || !is_open(x, y)) continue;
        const double thick = patch_at(x + 200, y + 60, 26, 0.40, 0.62);
        if (own(35) < 0.28 + 0.58 * thick) {
            const auto lawn_at = [&](double across, double down) { return land_->at(x + across - props_.x, y + down - props_.y).lawn; };
            const float to_x = lawn_at(-3, 0) - lawn_at(3, 0), to_y = lawn_at(0, -3) - lawn_at(0, 3);  // towards the way
            const double over = to_x / std::max(std::hypot(to_x, to_y), 0.01f) * own.between(33, 0, 3.4) + (own(34) - 0.5) * 4.0;
            planter_.add_blade(x, y, own.between(32, 2.0, 3.6 + 4.6 * thick), over, own.between(36, 0.55, 0.95));
        } else if (own(35) > 0.988) {
            planter_.add_pebble(x, y, own.between(37, 0.7, 1.6), own(38) < 0.35 ? Planter::kOchre : Planter::kGrey);
        }
        if (own(39) < 0.05 * thick && there.lawn > 0.5f) planter_.add_tuft(x, y, own.between(40, 2.0, 3.6), 5 + static_cast<int>(3 * own(41)), own.between(42, 4.5, 9.0));
    }
}

// Around a trunk it is damp and nobody walks: ferns at its sides, moss between its roots, mushrooms before them and leaves all around.
void MeadowBuilder::grow_roots(const Props::Trunk& trunk) {
    const Own own(trunk.x, trunk.y);
    planter_.go_to(Meadow::kOnUpper, 0);
    // Beneath the crown, only seen from behind the player. Cover the places where the long roots go underground.
    if (AllAround::is_on() && trunk.of_forest && forest_kind_at(trunk.x, trunk.y) != ForestKind::kAncient) {
        for (int i = 0; i < 6; i++) {
            const double side = i % 2 ? 1 : -1;
            const double x = trunk.x + side * own.between(500 + i, 9, 18);
            const double y = trunk.y - 14 * (1 + i / 2) + own.between(510 + i, -4, 3);
            planter_.add_fern(x, y, own.between(520 + i, 9, 15));
            planter_.add_sprout(x + 2 * side, y + 3, 4, own.between(530 + i, 6, 10));
        }
    }
    // The first place from there outwards where no root lies
    const auto beside_roots = [&](double& x, double& y) {
        constexpr double kStep = 1.5, kLow = 0.3;
        constexpr int kSteps = 10;
        const double across = x - trunk.x, down = y - trunk.y, far = std::max(std::hypot(across, down), 1.0);
        for (int i = 0; i < kSteps && wood_over(trunk.wood, trunk.turned, x - trunk.x, y - trunk.y) > kLow; i++) x += across / far * kStep, y += down / far * kStep;
    };
    const auto is_free = [&](double x, double y) { return is_open(x, y) && is_lawn(x, y, 1); };
    for (int i = 0; i < 6; i++) {
        const double side = i % 2 ? 1 : -1;
        double x = trunk.x + side * trunk.wide * own.between(40 + i, 1.5, 3.1), y = trunk.y + trunk.wide * own.between(50 + i, -0.5, 1.5);
        beside_roots(x, y);
        constexpr double kDeep = 2.3;  // from the first of its fronds to the last
        if (own(60 + i) < 0.62 && is_free(x, y) && is_open(x, y + kDeep)) planter_.add_fern(x, y, own.between(70 + i, 6.5, 12.5));
    }
    for (int i = 0; i < 3; i++) {
        const double turn = own.between(220 + i, 0, 1) * kPi, far = own.between(230 + i, 1.7, 2.5) * trunk.wide;
        double x = trunk.x + std::cos(turn) * far, y = trunk.y + std::sin(turn) * far * 0.8;
        beside_roots(x, y);
        if (own(240 + i) < 0.55 && is_open(x, y) && is_lawn(x, y, 4)) add_low(x, y, MeadowCard::kRosette, own.between(250 + i, 5.2, 7.8));
    }
    for (int i = 0; i < 7; i++) {
        const double turn = own.between(100 + i, -0.1, 1.1) * kPi, far = own.between(110 + i, 1.15, 2.3) * trunk.wide;
        double x = trunk.x + std::cos(turn) * far, y = trunk.y + std::sin(turn) * far * 0.85;
        beside_roots(x, y);
        if (is_free(x, y)) planter_.add_moss(x, y, own.between(120 + i, 1.2, 3.0), own(130 + i) < 0.6 ? MeadowCard::kDeep : MeadowCard::kFresh);
    }
    for (int i = 0; i < 3 && own(150) < 0.4; i++) {
        double x = trunk.x + (own(151) - 0.5) * trunk.wide * 2.6 + (i - 1) * 3.1, y = trunk.y + trunk.wide * 1.45 + (own(152 + i) - 0.5) * 2;
        beside_roots(x, y);
        if ((i == 0 || own(156 + i) < 0.7) && is_free(x, y)) planter_.add_mushroom(x, y);
    }
    for (int i = 0; i < 16; i++) {
        const double turn = own(180 + i) * 2 * kPi, far = own.between(200 + i, 1.4, 4.2) * trunk.wide;
        double x = trunk.x + std::cos(turn) * far, y = trunk.y + std::sin(turn) * far * 0.8;
        beside_roots(x, y);
        if (is_open(x, y)) lay_fallen(x, y);
    }
}

// It hangs from the castle's wall in a few curtains, long in their middle and single strands at their ends, and its first leaves lie on the coping. A second
// row of it grows out of the joints below.
void MeadowBuilder::hang_ivy(const Props::Coping& coping) {
    constexpr double kEvery = 2.4, kApart = 46, kBelow = 11, kOver = 1.75;
    // It hangs in curtains, longest in their middle, and the coping is bare between them. They end before the place where none may be, and not at once.
    const auto hangs = [&](double x) {
        double most = 0;
        for (double from = coping.left; from < coping.right; from += kApart) {
            const Own own(from, coping.y);
            const double middle = from + own.between(310, 12, kApart - 12), part = (x - middle) / own.between(311, 9, 19);
            most = std::max(most, own.between(312, 0.6, 1.0) * (1 - part * part));
        }
        return most * std::min(smooth(0, 12, x - coping.left), smooth(0, 12, coping.right - x));
    };
    for (int row = 1; row >= 0; row--) {
        for (double at = coping.left; at < coping.right; at += kEvery) {
            const Own own(at, coping.y + row);
            const double x = std::min(at + own(300) * kEvery, coping.right), much = hangs(x);
            if (own(301) > (row ? 1.5 * much - 0.62 : 1.3 * much)) continue;
            MeadowCard card;
            card.kind = MeadowCard::kFrond;
            card.count = MeadowCard::kIvy;
            card.x = x;
            card.y = coping.y - 0.1 * row;
            card.wide = own.between(302, 2.3, 3.3);
            card.high = std::min((row ? 6.0 : 6.8) + 11.0 * much * own.between(303, 0.55, 1.1), MeadowCard::kHighest);
            card.lean = (own(304) - 0.5) * 2.4;
            card.number = own(305);
            card.hue = own.between(306, 0.1, 0.6);
            card.light = row ? 0.86 : 1;
            planter_.go_to(Meadow::kOnUpper, coping.z - row * kBelow + kOver * own.between(307, 0.4, 1.5));
            planter_.add(card);
        }
    }
}

}  // namespace beyond
