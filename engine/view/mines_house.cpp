#include "view/mines_house.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/corner_light.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/storey_mason.h"

namespace beyond {

namespace {

using Box = PaintBox;
using Lot = MinesPlan::Lot;

constexpr double kPost = MinesPlan::kPost;
constexpr double kSill = 7, kPane = 10.5, kHalf = 4.4, kCross = 0.56;  // how high a pane begins, how high it is, half of how wide, and where the bar across it is
constexpr double kDoorHigh = 17;
constexpr double kLanternLow = 16.4;
constexpr int kSalt = 1000;                              // from one bay to the next in what is thrown for each

constexpr Box::Colour kLit = Box::kTopaz;                // the light behind a pane and in a lantern

enum Salt { kLook = 500, kHand, kStrong, kShade, kDeep, kTone };  // what a number is thrown for

}  // namespace

double MinesHouse::roll(int which, int salt) const { return chance(dice_, which, salt); }

MinesHouse::Panes MinesHouse::panes_of(const Bay& bay) {
    const double half = std::min((bay.right - bay.left) / 2 - 1.6, kHalf), middle = (bay.left + bay.right) / 2;
    return {middle - half, middle + half, kSill, kSill + kPane};
}

void MinesHouse::joints(double left, double right, double low, double high, double out, const Paint& paint) {
    const size_t first = timber_.corners().size();
    timber_.sheet(left, right, low, high, out, paint);
    shines_.spare(first, timber_.corners().size());
}

// Upright ones, no two quite as deep or as light, with the dark of their joints behind them
void MinesHouse::boards(double left, double right, double low, double high, int salt) {
    constexpr double kBoard = 4.2, kJoint = 0.22;
    const int count = timber_.is_fine() ? std::max(static_cast<int>(std::lround((right - left) / kBoard)), 1) : 1;
    if (count > 1) joints(left, right, low, high, street_.front - 0.5, painted(Box::kBark, Matter::kWood, 0.22, 1));
    for (int i = 0; i < count; i++) {
        const double from = left + (right - left) * i / count + (i ? kJoint : 0), to = left + (right - left) * (i + 1) / count - (i + 1 < count ? kJoint : 0);
        const Paint board = StreetTimber::wood(roll(salt + i, kTone) < 0.3 ? Box::kBrown : Box::kOchre, 0.66 + 0.18 * roll(salt + i, kShade), Modeller::kAlongSecond);
        timber_.sheet(from, to, low, high, street_.front + 0.3 * roll(salt + i, kDeep), board);
    }
}

void MinesHouse::bricks(double left, double right, double low, double high, int salt) {
    constexpr double kLong = 5.2, kCourse = 3.1, kJoint = 0.2;
    if (!timber_.is_fine()) return timber_.sheet(left, right, low, high, street_.front + 0.1, painted(Box::kRed, Matter::kRough, 0.72, 1));
    joints(left, right, low, high, street_.front - 0.2, painted(Box::kDarkRed, Matter::kRough, 0.5, 1));
    const int courses = std::max(static_cast<int>(std::lround((high - low) / kCourse)), 1), whole = std::max(static_cast<int>(std::lround((right - left) / kLong)), 1);
    const double tall = (high - low) / courses, wide = (right - left) / whole;
    for (int course = 0; course < courses; course++) {
        const bool is_moved = course % 2;
        for (int i = 0; i < whole + is_moved; i++) {
            const double from = std::max(left + (i - (is_moved ? 0.5 : 0)) * wide, left), to = std::min(left + (i + (is_moved ? 0.5 : 1)) * wide, right);
            if (to - from < 0.8) continue;
            const int which = salt + course * 30 + i;
            timber_.sheet(from + (from > left ? kJoint : 0), to - (to < right ? kJoint : 0), low + course * tall + kJoint, low + (course + 1) * tall - kJoint, street_.front + 0.25 * roll(which, kDeep),
                          painted(roll(which, kTone) < 0.25 ? Box::kDarkRed : Box::kRed, Matter::kRough, 0.80 + 0.25 * roll(which, kShade), 1));
        }
    }
}

// What is between two timbers
void MinesHouse::fill(double left, double right, double low, double high, int salt) {
    if (right - left < 0.4 || high - low < 0.4) return;
    if (look_ == kBoards) boards(left, right, low, high, salt);
    else if (look_ == kBricks) bricks(left, right, low, high, salt);
    else timber_.sheet(left, right, low, high, street_.front + 0.2, painted(Box::kTan, Matter::kPlaster, 0.74 + 0.08 * roll(salt, kShade), 0.86), timber_.is_fine() ? 2 : 1);
}

// Its wall, with room for what comes into it
void MinesHouse::around(const Bay& bay, int salt) {
    constexpr double kFrame = 1.5, kTop = kTall - 3;
    if (bay.what == Bay::kDoor) return fill(bay.left, bay.right, kDoorHigh + 2, kTop, salt);
    const Panes panes = panes_of(bay);
    const double low = panes.low - kFrame, high = panes.high + kFrame;
    fill(bay.left, bay.right, 0, low, salt);
    fill(bay.left, bay.right, high, kTop, salt + 200);
    fill(bay.left, panes.left - 1.2, low, high, salt + 400);
    fill(panes.right + 1.2, bay.right, low, high, salt + 600);
}

// Where a room is dark no pane is brighter than the ground in the light of his lamp, so he stays the brightest there. Where it has lamps a pane shines only if it is brighter
// than what these light.
double MinesHouse::strength() const { return (street_.is_dark ? 0.30 : 1.15) * std::sqrt(street_.light); }
double MinesHouse::strength_of(int salt) const { return strength() * (0.72 + 0.28 * roll(salt, kStrong)); }

// The light of a lamp somewhere in the room behind them: it stands on one side, and lower than their middle. Whatever else falls on them, they keep it. Only in a dark room,
// where that is little, the glass has the light of a cart as well. Or it would look, while that goes by, as if somebody had put the lamp out.
void MinesHouse::light(const Panes& panes, double out, double strong) {
    constexpr double kFar = 1.5, kLeast = 0.50;  // in halves of a pane, until as little is left
    const double half = panes.right - panes.middle(), x = panes.middle() + (roll(static_cast<int>(panes.left), kHand) < 0.5 ? -0.4 : 0.4) * half, up = 0.40;
    const Paint paint = street_.is_dark ? painted(kLit, Matter::kPlaster, 0.62, 1) : StoreyMason::steady_glow(kLit, 1);
    const double across[3] = {panes.left, panes.middle(), panes.right}, high[3] = {panes.low, panes.low + kPane * kCross, panes.high};
    for (int i = 0; i < 4; i++) {
        const int column = i % 2, row = i / 2;
        const double from = across[column], to = across[column + 1], low = high[row], top = high[row + 1];
        const auto there = [&](double at, double above) {
            const double far = std::hypot((at - x) / half, 2 * ((above - panes.low) / kPane - up)) / kFar;
            return strong * (kLeast + (1 - kLeast) * eased(1 - far));
        };
        std::vector<Corner>& corners = timber_.corners();
        const size_t first = corners.size();
        timber_.sheet(from, to, low, top, out, paint);
        const double lights[4] = {there(from, top), there(to, top), there(from, low), there(to, low)};
        if (street_.is_dark) {
            shines_.spare(first, corners.size());
            shines_.shine(corners, {timber_.place({from, out + 0.05, top}), timber_.place({to, out + 0.05, top}), timber_.place({from, out + 0.05, low}), timber_.place({to, out + 0.05, low})}, kLit, lights);
            continue;
        }
        for (size_t corner = 0; corner < 4; corner++) {
            Corner& one = corners[corners.size() - 4 + corner];
            one.colour = (one.colour & ~(255u << 16)) | static_cast<uint32_t>(std::lround(255 * std::clamp(lights[corner], 0.0, 1.0))) << 16;
        }
    }
}

// Its panes, the cross in them, a frame, and a sill that stands out
void MinesHouse::window(const Bay& bay, int salt) {
    // One looks along a wall at a side. Deep in that one would see them past their frame.
    const Panes panes = panes_of(bay);
    const double out = street_.front, deep = out + (street_.is_north ? -1.0 : 0.35), cross = panes.low + kPane * kCross, strong = bay.is_lit ? strength_of(salt) : 0;
    const size_t first = timber_.corners().size();
    if (bay.is_lit) light(panes, deep, strong);
    else timber_.sheet(panes.left, panes.right, panes.low, panes.high, deep, painted(Box::kDarkSlate, Matter::kGlass, 0.42, 1));
    const Paint bar = StreetTimber::wood(Box::kUmber, 0.85, Modeller::kAlongSecond), frame = StreetTimber::wood(Box::kDark, 0.86, Modeller::kAlongFirst);
    timber_.sheet(panes.middle() - 0.45, panes.middle() + 0.45, panes.low, panes.high, deep + 0.30, bar);
    timber_.sheet(panes.left, panes.right, cross, cross + 0.9, deep + 0.35, bar);
    if (timber_.is_fine() && street_.is_north) {
        timber_.side(panes.left, panes.low, panes.high, deep, out + 0.9, true, bar);
        timber_.side(panes.right, panes.low, panes.high, deep, out + 0.9, false, bar);
    }
    timber_.beam({panes.left - 1.5, panes.right + 1.5, panes.high, panes.high + 1.5, out - 0.2, out + 1.0}, frame);
    if (is_aside()) shines_.spare(first, timber_.corners().size());
    timber_.beam({panes.left - 1.7, panes.right + 1.7, panes.low - 1.5, panes.low, std::min(deep, out), out + 1.7}, frame);
    const size_t sill = timber_.corners().size();
    for (const double left : {panes.left - 1.2, panes.right}) timber_.post({left, left + 1.2, panes.low, panes.high, out - 0.2, out + 0.9}, frame);
    if (is_aside()) return shines_.spare(sill, timber_.corners().size());
    if (bay.is_lit) shines_.glow(timber_.corners(), timber_.place({panes.middle(), out + 1.8, panes.low + kPane * 0.45}), timber_.way({9, 0, 0}), timber_.way({0, 0, 12}), kLit, 0.20 * strong);
}

void MinesHouse::door(const Bay& bay, int salt) {
    const double out = street_.front - 0.9;
    const Paint iron = painted(Box::kDarkIron, Matter::kIron, 0.9, 1);
    const int boards = timber_.is_fine() ? 3 : 1;
    if (boards > 1) joints(bay.left, bay.right, 0, kDoorHigh, out - 0.4, painted(Box::kBark, Matter::kWood, 0.25, 1));
    for (int i = 0; i < boards; i++) {
        const double wide = bay.right - bay.left;
        timber_.sheet(bay.left + wide * i / boards + 0.12, bay.left + wide * (i + 1) / boards - 0.12, 0, kDoorHigh, out, StreetTimber::wood(Box::kDark, i % 2 ? 0.72 : 0.80, Modeller::kAlongSecond));
    }
    if (timber_.is_fine()) {
        for (const double high : {4.6, 13.4}) timber_.sheet(bay.left + 0.4, bay.right - 1.6, high, high + 1.1, out + 0.2, iron);
        const double hand = roll(salt, kHand) < 0.5 ? bay.right - 1.8 : bay.left + 1.0;
        timber_.sheet(hand, hand + 0.9, 8.2, 10.2, out + 0.4, iron);
    }
    timber_.beam({bay.left - 0.2, bay.right + 0.2, kDoorHigh, kDoorHigh + 2, out, out + 2}, StreetTimber::wood(Box::kUmber, 1, Modeller::kAlongFirst), StreetTimber::kNoEnd);
}

// It hangs from a short beam, higher than the load of a cart.
void MinesHouse::lantern(double x, double out) {
    constexpr double kLow = kLanternLow, kGlass = 4.2, kWide = 1.4;
    const double strong = lantern_strength();
    const Paint iron = painted(Box::kSoot, Matter::kIron, 1, 1);
    // From its top to its foot, and a flame in it
    const auto shine_at = [&](const StreetTimber& side, double middle, double half, double low, double high, double before, Box::Colour colour, double above, double below) {
        const Vector places[4] = {side.place({middle - half, before, high}), side.place({middle + half, before, high}), side.place({middle - half, before, low}), side.place({middle + half, before, low})};
        const double lights[4] = {above * strong, above * strong, below * strong, below * strong};
        shines_.shine(timber_.corners(), places, colour, lights);
    };
    const auto show = [&](const StreetTimber& side, double middle, double before) {
        shine_at(side, middle, kWide, kLow, kLow + kGlass, before + kWide + 0.05, kLit, 0.42, 0.85);
        shine_at(side, middle, 0.6, kLow + 0.3, kLow + 2.7, before + kWide + 0.1, Box::kWarmCream, 0.35, 0.75);
    };
    timber_.beam({x - 0.5, x + 0.5, kLow + 5.8, kLow + 6.8, street_.front, out + 0.8}, StreetTimber::wood(Box::kUmber, 0.9, Modeller::kAlongFirst));
    timber_.sheet(x - 0.15, x + 0.15, kLow + 4.6, kLow + 5.8, out, iron);
    timber_.post({x - kWide, x + kWide, kLow, kLow + kGlass, out - kWide, out + kWide}, painted(Box::kUmber, Matter::kGlass, 0.5, 1));
    show(timber_, x, out);
    if (AllAround::is_on()) {  // Whoever walks past sees both of its sides, too.
        for (const double way : {-1.0, 1.0}) show(timber_.turned({x, out, 0}, {0, way, 0}), 0, 0);
    }
    timber_.beam({x - 1.6, x + 1.6, kLow + kGlass, kLow + kGlass + 0.8, out - 1.6, out + 1.5}, iron);
    timber_.beam({x - 1.7, x + 1.7, kLow - 0.8, kLow, out + 1.4, out + 1.8}, iron);
    shines_.glow(timber_.corners(), timber_.place({x, out + 1.9, kLow + 2}), timber_.way({8, 0, 0}), timber_.way({0, 0, 11}), kLit, 0.26 * strong);
}

void MinesHouse::add_lights(const Lot& lot) {
    dice_ = lot.dice;
    int salt = 0;
    for (const Bay& bay : lot.bays) {
        salt += kSalt;
        if (!bay.is_lit) continue;
        // It falls out in front of the house, and more of it onto the planks than onto the wall beside.
        // Glass is always brighter than what it lights.
        const Panes panes = panes_of(bay);
        const double strong = (street_.is_dark ? 0.90 : 0.55) * strength_of(salt);
        const Vector before = timber_.place({panes.middle(), street_.front + 4.6, panes.low + kPane * 0.2});
        constexpr double kOnSill = 1.6;
        if (is_aside()) shines_.add({timber_.place({panes.middle(), street_.front + 1.2, panes.low + 2}), 8, kOnSill * strong});
        else shines_.add({before, 25, strong});
    }
    if (!lot.has_lantern) return;
    // That of a lantern comes from a little further out than it hangs, or one would see nothing of the fronts beside it.
    const Dot at = place_of_lantern(lot);
    shines_.add({timber_.place({at.x, at.y + 6, kLanternLow}), 30, (street_.is_dark ? 0.50 : 0.80) * lantern_strength()});
}

void MinesHouse::build(const Lot& lot) {
    dice_ = lot.dice;
    constexpr Look kLooks[] = {kBoards, kPlaster, kBricks};
    look_ = kLooks[std::min(static_cast<size_t>(roll(0, kLook) * 3), std::size(kLooks) - 1)];
    const size_t first = timber_.corners().size();
    int salt = 0;
    for (const Bay& bay : lot.bays) around(bay, salt += kSalt);
    const double back = street_.front - 3.4, out = street_.front + kProud;
    const Paint stands = StreetTimber::wood(Box::kUmber, 1, Modeller::kAlongSecond);
    for (const Bay& bay : lot.bays) timber_.post({bay.left - kPost, bay.left, 0, kTall - 3, back, out}, stands);
    timber_.post({lot.right - kPost, lot.right, 0, kTall - 3, back, out}, stands);
    timber_.beam({lot.left - 1, lot.right + 1, kTall - 3, kTall, back, out + 0.6}, StreetTimber::wood(Box::kUmber, 1.06, Modeller::kAlongFirst));
    // The rock hangs out over it and keeps the light away.
    darken(timber_.corners(), first, [&](const Corner& corner) { return 1 - 0.62 * eased((timber_.above(corner) - 14) / 12); });
    if (is_aside()) shines_.spare(first, timber_.corners().size());
    salt = 0;
    for (const Bay& bay : lot.bays) {
        salt += kSalt;
        if (bay.what == Bay::kDoor) door(bay, salt);
        else window(bay, salt);
    }
}

// Beside its door, or before the prop that it hangs from
Dot MinesHouse::place_of_lantern(const Lot& lot) const {
    constexpr double kOut = 3.2, kFromProp = 4.4;
    const auto door = std::find_if(lot.bays.begin(), lot.bays.end(), [](const Bay& bay) { return bay.what == Bay::kDoor; });
    if (door == lot.bays.end()) return {lot.lantern, street_.front + kFromProp};
    return {door == lot.bays.begin() ? door->left - kPost / 2 : door->right + kPost / 2, street_.front + kOut};
}

void MinesHouse::hang_lantern(const Lot& lot) {
    const Dot at = place_of_lantern(lot);
    lantern(at.x, at.y);
}

// Its light shows what is around it: some of the wall and of the street, a frame, and a sill.
void MinesHouse::show_panes(const Lot& lot) {
    constexpr double kReach = 20;
    dice_ = lot.dice;
    // Nothing else lights the wall and the street, so one does not see where those end.
    const Paint wall = StreetTimber::wood(Box::kOchre, 0, Modeller::kAlongSecond), planks = StreetTimber::wood(Box::kDark, 0, Modeller::kAlongSecond);
    const Paint frame = StreetTimber::wood(Box::kDark, 0.7, Modeller::kAlongFirst), bar = StreetTimber::wood(Box::kUmber, 0.6, Modeller::kAlongSecond);
    for (const Bay& bay : lot.bays) {
        if (!bay.is_lit) continue;
        const Panes panes = panes_of(bay);
        const double out = street_.front, cross = panes.low + kPane * kCross, strong = strength();
        timber_.floor(panes.middle() - kReach, panes.middle() + kReach, out - 0.2, out + MinesPlan::kBack, 0, planks);
        timber_.sheet(panes.middle() - kReach, panes.middle() + kReach, 0, kTall - 3, out - 0.2, wall);
        timber_.sheet(panes.left - 1.5, panes.right + 1.5, panes.low, panes.high + 1.5, out, frame);
        light(panes, out + 0.1, strong);
        timber_.sheet(panes.middle() - 0.45, panes.middle() + 0.45, panes.low, panes.high, out + 0.2, bar);
        timber_.sheet(panes.left, panes.right, cross, cross + 0.9, out + 0.2, bar);
        timber_.beam({panes.left - 1.7, panes.right + 1.7, panes.low - 1.5, panes.low, out, out + 1.7}, frame, StreetTimber::kNoEnd);
        shines_.glow(timber_.corners(), timber_.place({panes.middle(), out + 1.8, panes.low + kPane * 0.5}), timber_.way({10, 0, 0}), timber_.way({0, 0, 14}), kLit, 0.24 * strong);
        shines_.add({timber_.place({panes.middle(), out + 4.6, panes.low + kPane * 0.2}), kReach, 0.9 * strong});
    }
}

}  // namespace beyond
