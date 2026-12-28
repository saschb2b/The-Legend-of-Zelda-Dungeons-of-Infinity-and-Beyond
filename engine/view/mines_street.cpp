#include "view/mines_street.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/corner_light.h"
#include "view/matter.h"
#include "view/mines_rock.h"
#include "view/modeller.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Box = PaintBox;
using Lot = MinesPlan::Lot;

constexpr double kPi = 3.14159265358979, kNext = MinesPlan::kNext, kPier = MinesPlan::kPier, kHouse = MinesPlan::kFront;

enum Salt { kHangs = 600, kGoods, kWhich, kPlankOut, kPlankLight, kPlankHigh, kBeamLight, kTieLight, kTieAside, kTieOut, kLogOut, kLogLight };  // what a number is thrown for

// How light it still is up there
double light_on(int street) {
    constexpr double kLight[] = {1, 0.50, 0.24, 0.12, 0.07, 0.04};
    return kLight[std::clamp(street, 0, static_cast<int>(std::size(kLight)) - 1)];
}

// Whether nothing but his lamp shows what is there. The game keeps some rooms dark that have lamps of their own, and in those the town may shine as in any other.
bool has_only_his_lamp(const StoreySite& site) {
    return site.is_dark && std::none_of(site.marks.begin(), site.marks.end(), [](const UpperStorey::Mark& mark) { return mark.what == UpperStorey::Mark::kLamp; });
}

// At which of its ends a wall at a side meets one with rails on it (MinesStreet::meets_track_)
int end_at_a_track(const StoreySite& site, const UpperStorey::Run& run) {
    constexpr double kBeside = 4;
    const bool west = run.side == WallFrame::kWest;
    const bool meets = run.side != WallFrame::kNorth && std::any_of(site.runs.begin(), site.runs.end(), [&](const UpperStorey::Run& north) {
        return north.side == WallFrame::kNorth && std::fabs(north.at - run.from) < kBeside && std::fabs((west ? north.from : north.to) - run.at) < kBeside && plan_mines(site, north).has_rails();
    });
    return meets ? (west ? 1 : -1) : 0;
}

}  // namespace

ModelSpace MinesStreet::space_of(const StoreySite& site, const UpperStorey::Run& run, int number) {
    ModelSpace space{};
    const bool north = run.side == WallFrame::kNorth, west = run.side == WallFrame::kWest;
    const double high = site.walls.base() + site.walls.high() + number * kNext;
    space.corner = north ? Vector{0, run.at, high} : Vector{run.at, 0, high};
    space.right = north ? Vector{1, 0, 0} : Vector{0, west ? -1.0 : 1.0, 0};
    space.down = north ? Vector{0, 1, 0} : Vector{west ? 1.0 : -1.0, 0, 0};
    space.out = {0, 0, 1};
    space.light = light_on(number);
    space.light_down = 0.02 * space.light;
    space.least = 0.02;
    return space;
}

MinesStreet::MinesStreet(const StoreySite& site, const UpperStorey::Run& run, const MinesPlan& plan, int number, std::vector<Corner>& to)
    : plan_(plan), number_(number), seed_(static_cast<int>(site.dice % 1000003) + 7 * static_cast<int>(run.side) + 2903 * number), is_dark_(has_only_his_lamp(site)), is_simple_(!site.fine), meets_track_(number == 0 ? end_at_a_track(site, run) : 0), to_(to),
      timber_(space_of(site, run, number), site.fine && number == 0, to), shines_(site.is_dark, site.fine && number == 0), house_(timber_, {number, plan.is_north, is_dark_, front(), light_on(number)}, shines_) {
    if (number >= MinesPlan::kBuilt) return;
    for (const Lot& lot : street().lots) house_.add_lights(lot);
}

double MinesStreet::roll(int which, int salt) const { return chance(seed_, which, salt); }
bool MinesStreet::has_goods(const Lot& lot) const {
    constexpr double kNeeds = 14, kFromProp = 9;
    const auto& props = street().props;
    return is_north() && number_ == 0 && lot.what == Lot::kRock && lot.holds == Lot::kNothing && lot.wide() > kNeeds && chance(lot.dice, 0, kGoods) < 0.55 && std::none_of(props.begin(), props.end(), [&](double prop) { return std::fabs(prop - lot.middle()) < kFromProp; });
}

MinesStreet::Hollow MinesStreet::hollow_in(const Lot& lot) const {
    if (lot.holds != Lot::kNothing) return {lot.thing, 12, 20};
    return {lot.middle(), has_goods(lot) ? 8.0 : 0.0, 13};
}

void MinesStreet::darken_into(size_t first, double front, double deep) {
    const Vector out = timber_.way({0, 1, 0}), at = timber_.place({0, front, 0});
    darken(to_, first, [&](const Corner& corner) { return 1 + dot(Vector{static_cast<double>(corner.x), static_cast<double>(corner.y), at.z} - at, out) / deep; });
}
void MinesStreet::darken_up(size_t first) {
    darken(to_, first, [&](const Corner& corner) {
        const double up = std::max(timber_.above(corner) / kNext + number_, 0.0), below = std::floor(up);
        return light_on(static_cast<int>(below)) + (light_on(static_cast<int>(below) + 1) - light_on(static_cast<int>(below))) * (up - below);
    });
}

// --- The rock --------------------------------------------------------------------------------------------------------

void MinesStreet::lay(const Boulders& boulders, const Boulders::Place& place) {
    const size_t first = to_.size(), stones = lay_boulders(timber_, boulders, place);
    shines_.spare(first, is_north() ? stones : to_.size());  // as the walls of the houses at a side
}

// From the earth up to where the rock over the street begins. What stands before it has a hollow in it.
void MinesStreet::rock(double left, double right, int dice, const Lot* lot) {
    const Hollow hollow = lot ? hollow_in(*lot) : Hollow{};
    Boulders boulders;
    boulders.left = left, boulders.right = right, boulders.high = kHouse;
    const bool is_far = number_ > 0 || (!is_fine() && !is_north());
    boulders.wide = is_hardly_seen() ? 24 : is_far ? 13 : is_north() && is_fine() ? 9 : 10, boulders.tall = is_hardly_seen() ? kHouse : is_far ? kHouse / 2 : is_north() && is_fine() ? kHouse / 4 : kHouse / 3;
    boulders.stands = is_north() ? 3 : 2.4;
    boulders.laps = lot ? 1.6 : 0;
    boulders.bright = light_on(number_) * (is_north() ? 0.92 : 0.42);
    boulders.seed = dice;
    boulders.fine = number_ == 0 && is_north();
    boulders.cornered = is_fine() ? 0.6 : 0;
    lay(boulders, [&](double along, double up, double out) {
        constexpr double kDeep = 4;
        const double deep = hollow.half > 0 ? kDeep * eased(1.6 - 1.6 * std::fabs(along - hollow.middle) / hollow.half) * eased(1.5 - 1.5 * up / hollow.high) : 0;
        return Vector{along, front() + 0.2 + out - deep, up};
    });
}

// Large ones, which hang out over the fronts and carry the next street. Between two houses they come further down.
void MinesStreet::brow(double left, double right) {
    const auto hangs = [&](double along) {
        constexpr double kClear = 5;
        const auto& lots = street().lots;
        const bool is_free = std::none_of(lots.begin(), lots.end(), [&](const Lot& lot) { return lot.what != Lot::kRock && along > lot.left - 3 && along < lot.right + 3; }) &&
                             std::none_of(street().props.begin(), street().props.end(), [&](double prop) { return std::fabs(along - prop) < kClear; }) && (number_ > 0 || before_mouth({along, front() + 3, 0}) > 3);
        return is_free ? 1.5 + 4 * roll(static_cast<int>(std::lround(along)), kHangs) : 0.4;
    };
    const size_t first = to_.size();
    Boulders boulders;
    boulders.left = left, boulders.right = right, boulders.low = kHouse, boulders.high = kNext;
    const bool is_far = number_ > 0 || (!is_fine() && !is_north());
    boulders.wide = is_hardly_seen() ? 24 : is_far ? 14 : 12.5, boulders.tall = is_far ? MinesPlan::kBrow : MinesPlan::kBrow / 2;
    boulders.stands = is_north() ? 3.4 : 2.6;
    boulders.bright = is_north() ? 0.92 : 0.42;
    boulders.seed = seed_ + 60;
    boulders.fine = is_fine() && is_north();
    boulders.cornered = number_ == 0 ? 0.4 : 0;
    lay(boulders, [&](double along, double up, double out) {
        const double part = (up - kHouse) / MinesPlan::kBrow;
        return Vector{along, front() + 0.8 - 1.2 * part + out, up - (1 - std::clamp(part, 0.0, 1.0)) * hangs(along)};
    });
    darken_up(first);
}

// From the corner of the room to its free side, where it goes around and back. It leans back as the streets do.
void MinesStreet::pier(double corner, double inner) {
    constexpr double kAside = 8, kAround = 19;  // of the part that goes around: how far that is along the street, and the way on its face
    const double way = corner < inner ? 1 : -1, bends = inner - way * kAside, before = edge() - 3.4, deep = before - front() + 2, last = bends + way * kAround;
    const size_t first = to_.size();
    Boulders boulders;
    boulders.left = std::min(corner, last), boulders.right = std::max(corner, last), boulders.high = 2 * kNext;
    boulders.wide = 11.5, boulders.tall = 10;
    boulders.bright = is_north() ? 0.86 : 0.48;
    boulders.seed = seed_ + (way > 0 ? 70 : 90);
    boulders.fine = false;
    lay(boulders, [&](double along, double up, double out) {
        const double around = std::clamp((along - bends) * way / kAround, 0.0, 1.0) * kPi / 2, leans = MinesPlan::kBack * up / kNext;
        return Vector{around > 0 ? bends + way * (kAside + out) * std::sin(around) : along - way * leans * 0.5, before - deep * (1 - std::cos(around)) + out * std::cos(around) - leans, up};
    });
    darken_up(first);
    darken_inside(first);
}

// Of the miners: a post with a short beam on it, over what stands below
void MinesStreet::prop(double x) {
    constexpr double kHead = 2.4, kReach = 5.2;
    const double half = MinesPlan::kProp / 2, back = front() + 0.4, out = front() + 3.2;
    timber_.post({x - half, x + half, 0, kHouse - kHead, back, out}, StreetTimber::wood(Box::kDark, 0.94, Modeller::kAlongSecond));
    if (is_fine()) timber_.post({x - half - 0.35, x + half + 0.35, 0, 2.6, back, out + 0.3}, painted(Box::kDarkIron, Matter::kIron, 0.8, 1));
    timber_.beam({x - kReach, x + kReach, kHouse - kHead, kHouse + 0.4, back, out + 0.4}, StreetTimber::wood(Box::kUmber, 0.96, Modeller::kAlongFirst));
}

// Squared timber beside the water, from where that comes out of the rock to the edge
void MinesStreet::bank(double left, double right, double back) {
    constexpr double kHigh = 2.6, kLow = -1.2;
    const double out = edge() + 0.2;
    const Paint along = StreetTimber::wood(Box::kUmber, 0.92, Modeller::kAlongSecond), beside = StreetTimber::wood(Box::kUmber, 0.72, Modeller::kAlongFirst);
    timber_.floor(left, right, back, out, kHigh, along);
    timber_.side(left, 0, kHigh, back, out, false, beside);
    timber_.side(right, 0, kHigh, back, out, true, beside);
    timber_.sheet(left, right, kLow, kHigh, out, StreetTimber::wood(Box::kUmber, 0.8, Modeller::kCutEnd));
}

// A little broader than the fall that comes out of it. It is dark after a step. From there the water (falls.h) runs to the edge, between two beams on bare rock.
void MinesStreet::spring(const Lot& lot) {
    constexpr double kPost = 1.6, kHigh = 21, kDeep = 10, kBeam = 2.6;
    const double left = lot.left + kPost, right = lot.right - kPost, face = front() + 0.4;
    timber_.floor(lot.left, lot.right, front() - 3, edge(), -0.3, rock_of_the_mines(0.2, 1));
    timber_.sheet(left, right, 0, kHigh, face - kDeep, painted(Box::kBlack, Matter::kRough, 0.02, 1));
    const size_t first = to_.size();
    timber_.floor(left, right, face - kDeep, face, -0.2, rock_of_the_mines(0.5, 1));
    timber_.side(left, 0, kHigh, face - kDeep, face, true, rock_of_the_mines(0.4));
    timber_.side(right, 0, kHigh, face - kDeep, face, false, rock_of_the_mines(0.4));
    darken_into(first, face, kDeep);
    for (const double x : {left, right}) timber_.post({x - 1.6, x + 1.6, 0, kHigh, face - 2, face + 1.4}, StreetTimber::wood(Box::kDark, 0.9, Modeller::kAlongSecond));
    timber_.beam({left - 3.2, right + 3.2, kHigh, kHouse + 0.4, face - 2, face + 2}, StreetTimber::wood(Box::kDark, 0.96, Modeller::kAlongFirst));
    for (const double x : {lot.left + MinesPlan::kBank - kBeam, lot.right - MinesPlan::kBank}) bank(x, x + kBeam, face + 1.4);
}

// --- What lies and stands before it ----------------------------------------------------------------------------------

// Of its staves one sees the half before the wall. Its lid lies a little below its edge.
void MinesStreet::barrel(double x, double out) {
    constexpr double kRadius = 2.9, kSlim = 2.35, kHigh = 7;
    const auto round = [&](double part, double radius, double up) {
        const double way = kPi * (part * 1.1 - 0.05);
        return Vector{x - radius * std::cos(way), out + radius * std::sin(way), up};
    };
    const int sides = is_fine() ? 5 : 3;
    timber_.model().mantle(sides, 2, StreetTimber::wood(Box::kBrown, 0.74, Modeller::kAlongSecond), [&](double across, double above) { return round(across, above > 0.4 && above < 0.6 ? kRadius : kSlim, kHigh * above); });
    if (is_fine()) {
        const Paint iron = painted(Box::kDarkIron, Matter::kIron, 0.95, 1);
        for (const double low : {0.2, 0.72}) timber_.model().mantle(sides, 1, iron, [&](double across, double above) { return round(across, kSlim + (kRadius - kSlim) * 0.55 + 0.12, kHigh * (low + 0.13 * above)); });
    }
    // Its lid, from the far edge to the near one
    timber_.model().surface(sides, 2, StreetTimber::wood(Box::kOchre, 0.62, Modeller::kAlongFirst), [&](double across, double below) {
        const double way = kPi * (0.03 + 0.94 * across);
        return Vector{x - kSlim * std::cos(way), out + kSlim * std::sin(way) * (below * 2 - 1), kHigh};
    });
}

// Cut for the next props: they lie on each other and show their ends. Of each one sees the half above.
void MinesStreet::logs(double x, double out, int rows) {
    constexpr double kRadius = 1.75, kLong = 8, kRow = 1.72 * kRadius;
    const int sides = is_fine() ? 4 : 3;
    for (int row = 0; row < rows; row++) {
        const int count = rows - row;
        for (int i = 0; i < count; i++) {
            const int own = row * 10 + i;
            const double middle = x + (2 * i - (count - 1)) * kRadius, up = kRadius + row * kRow, front = out - 1.1 * roll(own, kLogOut), light = 0.86 + 0.24 * roll(own, kLogLight);
            const auto around = [&](double part, double radius, double at) { return Vector{middle - radius * std::cos(kPi * part), at, up + radius * std::sin(kPi * part)}; };
            timber_.model().surface(sides, 1, StreetTimber::wood(Box::kBrown, 0.62 * light, Modeller::kAlongSecond), [&](double across, double below) { return around(across, kRadius, front - kLong * (1 - below)); });
            timber_.model().surface(sides, 2, StreetTimber::wood(Box::kTan, light, Modeller::kCutEnd), [&](double across, double below) {
                return Vector{middle - kRadius * std::cos(kPi * across), front, up + kRadius * std::sin(kPi * across) * (1 - 2 * below)};
            });
        }
    }
}

// It lies on its side and shows its head: boards inside of a ring of staves, with a board across them and a tap.
void MinesStreet::cask(double x, double out) {
    constexpr double kRadius = 6.2, kStave = 0.95, kLong = 7, kUp = kRadius + 0.7;
    const int sides = is_fine() ? 6 : 4;  // of a half of it
    const auto around = [&](double part, double radius, double at) { return Vector{x - radius * std::cos(kPi * part), at, kUp + radius * std::sin(kPi * part)}; };
    timber_.beam({x - 5, x + 5, 0, 1.8, out - 2.4, out - 0.4}, StreetTimber::wood(Box::kUmber, 0.9, Modeller::kAlongFirst));
    timber_.model().surface(sides, 1, StreetTimber::wood(Box::kBrown, 0.86, Modeller::kAlongSecond), [&](double across, double below) { return around(across, kRadius, out - kLong * (1 - below)); });
    const Paint iron = painted(Box::kSoot, Matter::kIron, 1, 1);
    if (is_fine()) timber_.model().surface(sides, 1, iron, [&](double across, double below) { return around(across, kRadius + 0.15, out - 2.2 + 1.2 * below); });
    timber_.model().surface(2 * sides, 1, StreetTimber::wood(Box::kTan, 0.92, Modeller::kCutEnd), [&](double across, double below) { return around(0.5 + 2 * across, kRadius - kStave * below, out); });
    const double head = kRadius - kStave, deep = out - 0.7;
    timber_.model().surface(sides, 2, StreetTimber::wood(Box::kOchre, 0.96, Modeller::kAlongSecond), [&](double across, double below) {
        return Vector{x - head * std::cos(kPi * across), deep, kUp + head * std::sin(kPi * across) * (1 - 2 * below)};
    });
    timber_.beam({x - head + 0.7, x + head - 0.7, kUp - 0.2, kUp + 1.6, deep, out + 0.1}, StreetTimber::wood(Box::kDark, 0.92, Modeller::kAlongFirst), StreetTimber::kNoEnd);
    timber_.beam({x - 0.6, x + 0.6, kUp - 3.6, kUp - 2.5, deep, out + 1.6}, iron);
}

// In a hollow of the rock between two houses, clear of the track
void MinesStreet::goods(const Lot& lot) {
    const double x = lot.middle(), out = front() + 2.4, luck = chance(lot.dice, 1, kWhich);
    if (lot.holds == Lot::kCask) return cask(lot.thing, out);
    if (lot.holds == Lot::kLogs) return logs(lot.thing, out, 3);
    if (luck < 0.35) return barrel(x, out - 2.6);
    if (luck < 0.65) return logs(x, out - 0.4, 2);
    barrel(x - 3.1, out - 3.0);
    barrel(x + 3.1, out - 2.4);
}

// Beaten, as in the shops. Between the ties of a track it is half as light as those.
void MinesStreet::earth(double left, double right) {
    const double light = number_ ? 0.7 : plan_.has_rails() ? 0.46 : is_dark_ ? 0.62 : 0.82;
    timber_.floor(left, right, front() - 0.4, edge() - (number_ ? 0 : 1), 0, painted(Box::of_wall(kMinesWalls, 2), Matter::kEarth, light, 1), count_pieces(left, right));
}

// The lighter qualities ask for light only at the corners of a face. So whatever a cart goes along must not be long there.
int MinesStreet::count_pieces(double left, double right) const {
    constexpr double kLong = 26;
    return is_fine() || number_ || !plan_.has_rails() ? 1 : std::max(static_cast<int>(std::lround((right - left) / kLong)), 1);
}

// Across a walk without rails, no two quite as long. At a side one looks down on nothing else, so they are darker than the floor of the room, most of all before the
// houses, or they would lead the eye out of it.
void MinesStreet::planks(double left, double right) {
    constexpr double kLight = 0.72;
    const double back = front() - 1, broad = 9;
    const size_t first = to_.size();
    const int count = std::max(static_cast<int>(std::lround((right - left) / broad)), 1);
    const double wide = (right - left) / count, joint = is_fine() ? 0.2 : 0;
    if (is_fine()) timber_.floor(left, right, back, edge() - 1, -0.5, painted(Box::kBark, Matter::kWood, 0.2, 1));
    shines_.spare(first, to_.size());
    for (int i = 0; i < count; i++) {
        const double from = left + i * wide + joint, to = left + (i + 1) * wide - joint;
        const double out = edge() + (is_fine() ? roll(i, kPlankOut) - 0.5 : 0), high = is_fine() ? 0.3 * roll(i, kPlankHigh) : 0;
        // A joint would be thinner than a pixel in the lighter qualities, so there every other plank is of darker wood.
        const Paint plank = StreetTimber::wood(is_fine() || i % 2 ? Box::kDark : Box::kUmber, kLight * (0.80 + 0.16 * roll(i, kPlankLight)), Modeller::kAlongSecond);
        timber_.floor(from, to, back, out, high, plank);
        Paint end = plank;
        end.light *= 0.8;
        end.fibres = Modeller::kCutEnd;
        timber_.sheet(from, to, high - 1.4, high, out, end);
    }
    darken_into(first, edge(), 1.8 * (edge() - back));
    if (!is_north()) shines_.spare(first, to_.size());  // Beside a room a strip of lit planks looks like a door that is ajar.
}

// As the game draws it (tracks.h), only a little narrower: a tie every eight pixels with earth between them, and two rails whose heads are worn bright. The ends of the
// ties stand out beyond both rails. Without that nobody takes it for a track.
void MinesStreet::track(double left, double right) {
    constexpr double kEach = 8, kTie = 1.4, kThick = 0.95, kFrom = -13.3, kUntil = -0.7;
    constexpr int kWorn = 3;  // the lightest brown of the rock but one, like those on the ground
    const int first = static_cast<int>(std::ceil(left / kEach)), last = static_cast<int>(std::ceil(right / kEach)) - 1;  // One at the right end belongs to what goes on there.
    for (int i = first; i <= last; i++) {
        const double x = i * kEach + 0.5 * (roll(i, kTieAside) - 0.5), until = kUntil - 0.5 * roll(i, kTieOut);
        const Paint tie = StreetTimber::wood(Box::of_wall(kMinesWalls, kWorn), 0.64 + 0.20 * roll(i, kTieLight), Modeller::kAlongSecond);
        timber_.floor(x - kTie, x + kTie, kFrom + 0.7 * roll(i + 500, kTieOut), until, kThick, tie);
        if (!is_fine()) continue;
        Paint end = tie;
        end.light *= 0.7;
        end.fibres = Modeller::kCutEnd;
        timber_.sheet(x - kTie, x + kTie, 0, kThick, until, end);
    }
    // Only its head is bright. Rust does not gleam, or there would be sparks in the dark of a tunnel.
    const Paint foot = painted(Box::of_wall(kMinesWalls, 2), Matter::kEarth, 0.8, 1), head = painted(Box::of_wall(kMinesWalls, 3), Matter::kIron, 0.82, 1);
    for (const double out : kRails) {
        const size_t before = to_.size();
        if (is_fine()) timber_.floor(left, right, out - 0.68, out + 0.68, kThick + 0.3, foot);
        timber_.sheet(left, right, kThick, kRailTop, out + 0.4, foot);
        shines_.spare(before, to_.size());
        timber_.floor(left, right, out - 0.4, out + 0.4, kRailTop, head, count_pieces(left, right));
    }
}

void MinesStreet::edge_beam(double left, double right) {
    constexpr double kEach = 8, kGroove = 0.35, kHigh = 1.6;  // so low that one sees the ends of the ties behind it
    const double out = edge() - 0.8, back = out - 2.2;
    const bool is_cut = is_fine() && is_north();
    const int count = is_cut ? std::max(static_cast<int>(std::lround((right - left) / kEach)), 1) : count_pieces(left, right);
    const double wide = (right - left) / count, groove = is_cut ? kGroove : 0;
    if (is_cut) timber_.beam({left, right, 0, kHigh - 0.3, back + 0.3, out - 0.3}, StreetTimber::wood(Box::kUmber, 0.8, Modeller::kAlongFirst));
    for (int i = 0; i < count; i++) {
        const int ends = (i == 0 ? StreetTimber::kLeftEnd : 0) | (i + 1 == count ? StreetTimber::kRightEnd : 0);
        timber_.beam({left + i * wide + (i ? groove : 0), left + (i + 1) * wide - (i + 1 < count ? groove : 0), 0, kHigh, back, out},
                     StreetTimber::wood(Box::kBrown, 0.70 + 0.08 * roll(i, kBeamLight), Modeller::kAlongFirst), static_cast<StreetTimber::Ends>(ends));
    }
}

// --- All of it ---------------------------------------------------------------------------------------------------------

void MinesStreet::build(Part part) {
    const std::vector<Lot>& lots = street().lots;
    if (lots.empty()) return;
    const size_t first = to_.size();
    // Around a corner it goes on to the edge of the street there. In one that along the north goes on behind the rock, and that at a side begins before it.
    const double other = is_north() ? MinesPlan::edge_of(false, number_) : MinesPlan::front_of(true, number_), meets = is_north() ? 10 : 3;
    const auto more = [&](double how) { return how > 0 ? kPier + meets : how < 0 ? other - MinesPlan::front_of(!is_north(), number_) : 0; };
    const double left = lots.front().left - more(plan_.left), right = lots.back().right + more(plan_.right);
    if (part == kGround) lay_ground(left, right);
    else if (part == kHouses) build_houses();
    else if (part == kRock) build_rock(left, right);
    else build_things(left, right);
    shines_.lay(to_, first);
}

void MinesStreet::lay_ground(double left, double right) {
    if (number_ == 0 && plan_.has_rails()) return lay_track(left, right);
    const size_t first = to_.size();
    for (const MinesPlan::Stretch& piece : plan_.without_springs(number_, left, right)) {
        if (number_ == 0) planks(piece.left, piece.right);
        else earth(piece.left, piece.right);
    }
    darken_inside(first);
}

void MinesStreet::build_houses() {
    for (const Lot& lot : street().lots) {
        if (lot.what == Lot::kHouse) house_.build(lot);
        else if (lot.what == Lot::kSpring) spring(lot);
    }
}

// It stands before the fronts of the houses.
void MinesStreet::build_rock(double left, double right) {
    const std::vector<Lot>& lots = street().lots;
    const size_t first = to_.size();
    if (plan_.left > 0) rock(left, lots.front().left, seed_ + 50);
    if (plan_.right > 0) rock(lots.back().right, right, seed_ + 51);
    darken_inside(first);
    for (const Lot& lot : lots) {
        if (lot.what == Lot::kRock) rock(lot.left, lot.right, lot.dice, &lot);
    }
    for (const double x : street().props) prop(x);
    if (number_ > 0 || !plan_.has_rails()) return;
    post_at_mouth(plan_.begins, 1, false);
    post_at_mouth(plan_.stops, -1, false);
}

void MinesStreet::build_things(double left, double right) {
    brow(left, right);
    for (const Lot& lot : street().lots) {
        if (hollow_in(lot).half > 0) goods(lot);
        if (lot.has_lantern) house_.hang_lantern(lot);
    }
    // From above nothing of a cart lies over the beam, and so its lantern shines on that.
    if (number_ == 0 && !AllAround::is_on()) lay_edge();
}

void MinesStreet::build_before() {
    if (AllAround::is_on() && !street().lots.empty()) lay_edge();
}

void MinesStreet::lay_edge() {
    const std::vector<Lot>& lots = street().lots;
    // Around a corner the beam of the north lies before that of the side, and in one it goes on to that, or to the post at the mouth of a tunnel.
    const double other = is_north() ? MinesPlan::edge_of(false, number_) - 0.8 : MinesPlan::edge_of(true, number_) - 3;
    const auto more = [&](double how, int end) { return how < 0 ? other - MinesPlan::front_of(!is_north(), number_) : how > 0 ? kPier + (is_north() ? 0.5 : meets_track_ == end ? -6.4 : -1.7) : 0; };
    const size_t first = to_.size();
    for (const MinesPlan::Stretch& piece : plan_.without_springs(number_, lots.front().left - more(plan_.left, -1), lots.back().right + more(plan_.right, 1))) edge_beam(piece.left, piece.right);
    darken_inside(first);
    if (!is_north()) shines_.spare(first, to_.size());
}

void MinesStreet::build_piers() {
    constexpr double kFrom = 26, kUntil = 1;  // outside of the corner
    if (plan_.left > 0) pier(plan_.begins - kFrom, plan_.begins - kUntil);
    if (plan_.right > 0) pier(plan_.stops + kFrom, plan_.stops + kUntil);
}

void MinesStreet::show_panes() {
    const size_t first = to_.size();
    for (const Lot& lot : street().lots) house_.show_panes(lot);
    shines_.lay(to_, first);
}

}  // namespace beyond
