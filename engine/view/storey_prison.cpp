#include "view/storey_prison.h"

#include <algorithm>
#include <cmath>

#include "view/corner_light.h"
#include "view/hall.h"
#include "view/storey_mason.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

constexpr double kPi = 3.14159265358979;
constexpr UpperStorey::Rhythm kRhythm{41, 20, 41, 11.5, 11.5, 5, false};
constexpr double kPier = kRhythm.pier, kStout = 2.2, kFoot = 2.9;  // half as wide as one, how far it stands out, and its foot, which lies on the ledge below
// Over the crown of the wall below: a sill, the openings with their round corners, the second ledge, and where the last stones are lost in the dark
constexpr double kSill = 4, kHead = kSill + 14, kRound = 5, kLedge = 22, kOver = 28, kDark = 56, kOverPier = 140;
constexpr double kProud = 1.2;    // The second ledge stands out so far,
constexpr double kDeep = 4.5;     // and so far it is from the room to the passage behind the wall. Of its floor one sees no more than
constexpr double kSeen = 20;      // that, and never what is beyond
constexpr double kBetween = 4.6;  // from one bar to the next

class PrisonWall : public StoreyMason {
public:
    PrisonWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, {0.0125, 0.034, 0.03}) {}
    void behind(const std::vector<PrisonBay>& bays) const;  // the bars, which have the light of a lantern there,
    void before(const std::vector<PrisonBay>& bays) const;  // and the wall with them, which has none of it

private:
    void passage() const;
    void opening(const PrisonBay& bay) const;
    void shaft(double left, double right) const;
    void gloom(const PrisonBay& bay) const;
    void bars(const PrisonBay& bay) const;
    void field(const PrisonBay& bay) const;
    void pier(double place) const;
    // At the sides one looks down along the wall. There only what is close to its face is seen in an opening.
    double bars_at() const { return is_north() ? 1.9 : 0.9; }
    double sky_at() const { return is_north() ? kDeep : 1.6; }
};

// Its floor, and the dark beyond that. Between two corners there are places enough for the light that goes along it.
void PrisonWall::passage() const {
    constexpr double kPiece = 14;
    const double from = std::min(right_of(into_corner(run_.from)), right_of(into_corner(run_.to))), wide = std::fabs(into_corner(run_.to) - into_corner(run_.from));
    const int pieces = std::max(static_cast<int>(std::lround(wide / kPiece)), 1);
    Modeller model = at(0.62);
    model.surface(1, 1, stone(0, 0), [&](double across, double below) { return Vector{from + wide * across, -kSeen, kHead + kSeen + (kSill - kHead - kSeen) * below}; });
    model.surface(pieces, 1, own_stone(0.24), [&](double across, double below) { return Vector{from + wide * across, -kSeen + (kSeen - kDeep) * below, kSill}; });
}

// The sill in it and both sides
void PrisonWall::opening(const PrisonBay& bay) const {
    const double middle = right_of(bay.middle), left = middle - bay.half, right = middle + bay.half;
    Modeller model = at(0.62);
    model.surface(site_.fine ? 2 : 1, 1, own_stone(0.55), [&](double across, double below) { return Vector{left + (right - left) * across, -kDeep * (1 - below), kSill}; });
    if (bay.day) shaft(left, right);
    for (const bool at_left : {true, false}) {
        const double side = at_left ? left : right;
        model.surface(1, 1, own_stone(0.55), [&](double across, double below) { return Vector{side, at_left ? -kDeep * (1 - across) : -kDeep * across, kHead + (kSill - kHead) * below}; });
    }
}

// A shaft goes up from there to the yard of the castle, between night and morning. One sees its far wall, right behind the bars, so that it fills the opening from wherever one looks:
// blocks that get darker the deeper they lie, for all light falls in from above. None of its faces lies on another one, or the one that is drawn last would hide the day.
void PrisonWall::shaft(double left, double right) const {
    constexpr int kCourses = 3;
    constexpr PaintBox::Colour kBlocks[kCourses] = {PaintBox::kGreyLinen, PaintBox::kSteel, PaintBox::kPaleIron};
    constexpr PaintBox::Colour kJoints[kCourses] = {PaintBox::kPaleIron, PaintBox::kPaleIron, PaintBox::kIron};  // beside and below them
    constexpr double kJoint = 0.22;
    constexpr double kCuts[kCourses] = {0.38, 0.70, 0.46};
    const double joint = site_.fine ? kJoint : 0, tall = (kHead - kSill) / kCourses;
    Modeller model = at(0.62);
    const auto face = [&](double from, double to, double high, double low, PaintBox::Colour colour) {
        if (to - from < 0.01 || high - low < 0.01) return;
        model.surface(1, 1, glow(colour), [&](double across, double below) { return Vector{from + (to - from) * across, -sky_at(), high + (low - high) * below}; });
    };
    for (int course = 0; course < kCourses; course++) {
        const bool last = course + 1 == kCourses;
        const double high = kHead - tall * course - (course ? joint : 0), low = kHead - tall * (course + 1) + (last ? 0 : joint), cut = left + (right - left) * kCuts[course];
        face(left, cut - joint, high, low, kBlocks[course]);
        face(cut - joint, cut + joint, high, low, kJoints[course]);
        face(cut + joint, right, high, low, kBlocks[course]);
        if (!last) face(left, right, low, low - 2 * joint, kJoints[course]);
    }
}

// The light of a lantern comes from below: under its head an opening stays dark. That light heeds no corner's own one, so there is a shade before it.
void PrisonWall::gloom(const PrisonBay& bay) const {
    constexpr double kMuch = 0.62, kFrom = 0.5;  // The second one is where the upper end of it lies in a shade that is full up to 0.6 (soft_shade).
    if (bay.day) return;
    const double middle = right_of(bay.middle), before = -bars_at() - 0.9;
    const size_t first = to_.size();
    at(1).surface(1, 1, own_stone(1), [&](double across, double below) { return Vector{middle + bay.half * (2 * across - 1), before, kHead + (kSill - kHead) * below}; });
    const float half = to_[first].z + (to_[first + 2].z - to_[first].z) / 2;
    for (size_t i = first; i < to_.size(); i++) to_[i].colour = body_colour(0, to_[i].z > half ? kFrom : 1, 255 * kMuch, Matter::kShade), to_[i].u = to_[i].v = 0;
}

void PrisonWall::bars(const PrisonBay& bay) const {
    const int count = std::max(static_cast<int>(std::lround(2 * bay.half / kBetween)) - 1, 2);
    const double between = 2 * bay.half / (count + 1), middle = right_of(bay.middle);
    Paint iron = painted(PaintBox::kDarkIron, Matter::kIron, 0.6);
    iron.foot = 1;
    const Outline round{{-1, 0}, {-0.6, 0.8}, {0.6, 0.8}, {1, 0}}, plain{{-1, 0.4}, {1, 0.4}};
    Modeller model = at(0.9);
    for (int i = 1; i <= count; i++) {
        model.pillar(middle - bay.half + between * i, -bars_at(), site_.fine ? round : plain, {{kSill, 0.95, 0.95}, {kHead, 0.95, 0.95}}, iron);
    }
}

// The wall around an opening, in one piece from its edge to the ends of the bay
void PrisonWall::field(const PrisonBay& bay) const {
    const double middle = right_of(bay.middle), west = std::min(right_of(bay.from), right_of(bay.to)), east = std::max(right_of(bay.from), right_of(bay.to));
    const Paint wall = own_stone(0.94);
    if (bay.half <= 0) return courses(bay.from, bay.to, kSill, kLedge, 0, wall, {20, 9, 0.26, 0.75, 0.5});
    const int pieces = site_.fine ? 3 : 2;  // of a round corner. Its middle belongs to the corner of the field
    struct Place {
        Dot edge, end;  // x, and how high
    };
    std::vector<Place> places{{{middle - bay.half, kSill}, {west, kSill}}};
    for (const int side : {-1, 1}) {
        for (int i = 0; i <= pieces; i++) {
            const int step = side < 0 ? i : pieces - i;
            const double angle = kPi / 2 * step / pieces, x = middle + side * (bay.half - kRound + kRound * std::cos(angle)), high = kHead - kRound + kRound * std::sin(angle);
            places.push_back({{x, high}, step == 0 ? Dot{side < 0 ? west : east, high} : step == pieces ? Dot{x, kLedge} : Dot{step * 2 <= pieces ? (side < 0 ? west : east) : (x + (side < 0 ? west : east)) / 2, kLedge}});
        }
    }
    places.push_back({{middle + bay.half, kSill}, {east, kSill}});
    const int count = static_cast<int>(places.size()) - 1;
    Modeller model = at(0.82);
    model.surface(count, 1, wall, [&](double across, double below) {
        const Place& place = places[static_cast<size_t>(std::lround(across * count))];
        const Dot& dot = below < 0.5 ? place.end : place.edge;
        return Vector{dot.x, 0, dot.y};
    });
    if (!site_.fine) return;
    // Its worn edge at both sides, which takes the light. Over the opening it looks down, and nobody sees it.
    constexpr double kWorn = 1.1;
    for (const bool at_left : {true, false}) {
        model.surface(pieces, 1, own_stone(1), [&](double across, double below) {
            const int step = static_cast<int>(std::lround((at_left ? across : 1 - across) * pieces));
            const Dot& dot = places[static_cast<size_t>(at_left ? step : count - step)].edge;
            const double in = below * kWorn, out = at_left ? -1.0 : 1.0;
            return Vector{dot.x - out * in * 0.2, -in, dot.y};
        });
    }
    // The joints of the blocks beside it and over it
    const Paint joint = stone(0, 0.9);
    const auto line = [&](double from, double to, double low, double high) {
        model.surface(1, 1, joint, [&](double across, double below) { return Vector{from + (to - from) * across, 0.05, high + (low - high) * below}; });
    };
    constexpr double kWide = 0.5, kMiddle = kSill + 7;
    line(west + kPier, middle - bay.half, kMiddle, kMiddle + kWide);
    line(middle + bay.half, east - kPier, kMiddle, kMiddle + kWide);
    for (const double x : {middle - bay.half * 0.42, middle + bay.half * 0.42}) line(x, x + kWide, kHead, kLedge);
}

// It stands on the ledge, or on the head of the pilaster below it, and its top slopes back to the wall: what stands out up there hides what is below it from the sides.
void PrisonWall::pier(double place) const {
    const bool stands = std::any_of(site_.marks.begin(), site_.marks.end(), [&](const Mark& mark) { return mark.what == Mark::kPillar && mark.side == run_.side && std::fabs(mark.at - place) < 1; });
    const double foot = stands ? 2.4 : 0, middle = right_of(place);
    const Outline fine{{-1, 0}, {-1, 0.72}, {-0.86, 1}, {0.86, 1}, {1, 0.72}, {1, 0}}, plain{{-1, 0}, {-1, 1}, {1, 1}, {1, 0}};
    Modeller model = at(0.9);
    model.pillar(middle, 0, site_.fine ? fine : plain, {{foot, kPier + 0.5, kFoot}, {kSill + 0.6, kPier + 0.5, kFoot}, {kSill + 1.4, kPier, kStout}, {kLedge - 0.6, kPier, kStout}, {kLedge + 2.4, kPier - 0.8, kProud}}, own_stone(1));
    if (!site_.fine) return;
    for (const double high : {kSill + 7.4, kSill + 13}) {
        model.surface(1, 1, stone(0, 0.9), [&](double across, double below) { return Vector{middle + (across * 2 - 1) * kPier * 0.88, kStout + 0.05, high + 0.5 * (1 - below)}; });
    }
}

void PrisonWall::behind(const std::vector<PrisonBay>& bays) const {
    const size_t begun = to_.size();
    passage();
    for (const PrisonBay& bay : bays) {
        if (bay.half > 0) opening(bay), gloom(bay);
    }
    finish();  // Only what stands behind the bars is put in order with what lies around the room (StoreyBuilder::kEdges).
    lose_in_gaps(begun);
}

void PrisonWall::before(const std::vector<PrisonBay>& bays) const {
    const size_t begun = to_.size();
    for (const PrisonBay& bay : bays) {
        if (bay.half > 0) bars(bay);
        field(bay);
    }
    // Between the last piers and the corners
    const double first = bays.empty() ? run_.to : bays.front().from, last = bays.empty() ? run_.to : bays.back().to;
    if (first - run_.from > 1) courses(into_corner(run_.from), first, kSill, kLedge, 0, own_stone(0.94), {20, 9, 0.26, 0.75, 0.5});
    if (run_.to - last > 1) courses(last, into_corner(run_.to), kSill, kLedge, 0, own_stone(0.94), {20, 9, 0.26, 0.75, 0.5});
    const std::vector<double> places = ends_of(run_, std::vector<UpperStorey::Bay>(bays.begin(), bays.end()));
    // The ledge of the wall below goes back to where this one stands, and on it lies the sill.
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, 1.4}}, places, own_stone(1));
    moulding({{0, 1.5}, {kSill - 1.2, 1.5}, {kSill, 0.4}, {kSill, -0.6}}, places, own_stone(1));
    moulding({{kLedge - 2.4, 0.08}, {kLedge, 0.08}}, places, own_stone(0.36));
    // In a tall window one sees nine more courses over a pier. Carry them into both recesses, but leave the outer sides in the dark.
    const bool behind_pier = run_.is_across() && std::any_of(site_.runs.begin(), site_.runs.end(), [](const Run& run) { return run.between; });
    const double high = run_.between || behind_pier ? kOverPier : kDark;
    courses(into_corner(run_.from), into_corner(run_.to), kOver, high, -0.6, own_stone(0.9), {24, 9.4, 0.3, 0.8, 0.5});
    flat(into_corner(run_.from), into_corner(run_.to), high, top(), -0.6, stone(0, 0));
    moulding({{kLedge - 0.4, kProud}, {kLedge + 3.4, kProud}, {kLedge + 4.4, 0.4}, {kOver, 0.4}, {kOver + 0.4, -1.3}}, places, own_stone(1));
    for (const PrisonBay& bay : bays) pier(bay.from);
    if (!bays.empty()) pier(bays.back().to);
    lose_in_gaps(begun);
}

// One wall after the other
template <void (PrisonWall::*Build)(const std::vector<PrisonBay>&) const>
bool build(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count) (PrisonWall(site, site.runs[at], to).*Build)(lay_prison_bays(site, site.runs[at]));
    return at + 1 < count;
}

std::vector<UpperStorey::Opening> openings(const StoreySite& site) {
    std::vector<UpperStorey::Opening> all;
    const double crown = site.walls.base() + site.walls.high();
    for (const Run& run : site.runs) {
        for (const PrisonBay& bay : lay_prison_bays(site, run)) {
            if (bay.half > 0) all.push_back({run.side, bay.middle, run.at, crown + kSill, kHead - kSill, bay.half, bay.day});
        }
    }
    return all;
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.raise = build<&PrisonWall::behind>;
    hall.before = build<&PrisonWall::before>;
    hall.opens = openings;
    hall.windows = RoomWindow::kPassage;
    hall.carries = 1.23;
    hall.back = {0.005f, 0.005f, 0.007f};
    hall.moment.goes = make_a_round;
    hall.moment.apart = 3600;
    hall.moment.more = 1800;
    hall.moment.behind = true;
    return hall;
}

std::vector<PrisonBay> lay_open_bays(const StoreySite& site, const Run& run);

// The day comes into a room that the game does not keep dark, through its longest wall in the west, or where there is no place for it through that in the east.
bool has_day(const StoreySite& site, const Run& run) {
    const auto is_longer = [&](const Run& other) { return other.side == run.side && other.to - other.from > run.to - run.from; };
    if (site.is_dark || (run.side != WallFrame::kWest && run.side != WallFrame::kEast) || std::any_of(site.runs.begin(), site.runs.end(), is_longer)) return false;
    return run.side == WallFrame::kWest || std::none_of(site.runs.begin(), site.runs.end(), [&](const Run& other) {
        if (other.side != WallFrame::kWest) return false;
        const std::vector<PrisonBay> bays = lay_open_bays(site, other);
        return std::any_of(bays.begin(), bays.end(), [](const PrisonBay& bay) { return bay.day; });
    });
}

constexpr double kBeside = 3, kLeast = 6;      // of wall between a pier and an opening, and half of the narrowest one
constexpr double kToCorner = 7.5, kNarrow = 28;  // The last pier stands so close to a corner, if there is room for one more bay as narrow as that.

std::vector<PrisonBay> lay_open_bays(const StoreySite& site, const Run& run) {
    std::vector<PrisonBay> bays;
    for (const UpperStorey::Bay& bay : fill_with_bays(run, site.marks, kRhythm, kToCorner, kNarrow)) {
        PrisonBay one;
        static_cast<UpperStorey::Bay&>(one) = bay;
        one.middle = (bay.from + bay.to) / 2;
        one.half = std::min(kRhythm.niche, (bay.to - bay.from) / 2 - kPier - kBeside);
        if (one.half < kLeast) one.half = 0;
        bays.push_back(one);
    }
    if (!has_day(site, run)) return bays;
    constexpr double kAway = 12, kScreen = 224;  // The first: from a door or a flame
    const auto is_free = [&](const PrisonBay& bay) {
        return bay.half > 0 && site.is_bare(run, bay.middle - bay.half, bay.middle + bay.half) && std::none_of(site.marks.begin(), site.marks.end(), [&](const Mark& mark) { return mark.side == run.side && mark.what != Mark::kPillar && std::fabs(mark.at - bay.middle) < bay.half + kAway; });
    };
    std::vector<double> places;
    for (const PrisonBay& bay : bays) {
        if (is_free(bay)) places.push_back(bay.middle);
    }
    // In the south that wall leans out of the picture and then fades, and right beside the corner half of the light would lie on the wall in the north. So it comes in there only
    // where nothing else is free.
    constexpr double kBesideWall = 36, kShown = 100, kHidden = 110;
    const double fades = run.to - UpperStorey::kFades, shown = std::max(run.from + kShown, run.to - kHidden);
    for (const auto& [first, last] : {std::pair{run.from + kBesideWall, shown}, std::pair{run.from, shown}, std::pair{run.from, fades}}) {
        Run seen = run;
        seen.from = first, seen.to = last;
        const std::vector<double> drawn = site.draw_lots(seen, places, fades - run.from > 1.5 * kScreen ? 2 : 1, 2 * kRhythm.wide);
        for (const double place : drawn) std::find_if(bays.begin(), bays.end(), [place](const PrisonBay& each) { return each.middle == place; })->day = true;
        if (!drawn.empty()) break;
    }
    return bays;
}

}  // namespace

const Hall& hall_of_the_prison() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

std::vector<PrisonBay> lay_prison_bays(const StoreySite& site, const Run& run) {
    if (!site.above) return lay_open_bays(site, run);
    std::vector<PrisonBay> bays = lay_as_above(site, run, kToCorner, lay_open_bays);
    for (PrisonBay& bay : bays) {
        const double half = std::min(bay.half, (bay.to - bay.from) / 2 - kPier - kBeside);
        if (half < bay.half) bay.half = half < kLeast ? 0 : half, bay.middle = (bay.from + bay.to) / 2;
        if (bay.half <= 0) bay.day = false;
    }
    return bays;
}

// Along the longest wall in the north, once from the left and once from the right. The first time he is already on his way.
bool make_a_round(const UpperStorey& storey, int times, int age, Lamp& lamp) {
    constexpr double kPace = 10.0 / 60;                 // pixels in a step
    constexpr double kFar = 40, kUp = 40, kReach = 90;  // behind the bars and over the crown of the wall, and so far its light gets
    constexpr double kCorner = 26, kComes = 14;         // There he comes around the corner, and on so many pixels his light grows.
    constexpr double kStep = 34;                        // from one of his steps to the next one of the same foot
    const Run* way = nullptr;
    for (const Run& run : storey.runs) {
        if (run.side == WallFrame::kNorth && (!way || run.to - run.from > way->to - way->from)) way = &run;
    }
    if (!way) return false;
    const double from = way->from + kCorner, length = way->to - kCorner - from, begins = times == 0 ? std::min(length / 4, 60.0) : 0, gone = begins + age * kPace;
    if (gone >= length) return false;
    const double there = eased(std::min(gone - begins, length - gone) / kComes), swings = 2 * kPi * age / kStep;
    lamp.x = static_cast<float>(from + (times % 2 ? length - gone : gone) + 0.9 * std::sin(swings));
    lamp.y = static_cast<float>(way->at - kFar);
    lamp.z = static_cast<float>(storey.crown + kUp + 0.7 * std::cos(2 * swings));
    lamp.reach = static_cast<float>(kReach);
    lamp.colour = Colour{1.4f, 0.86f, 0.40f} * static_cast<float>(there);  // Weaker than any flame in the room: the gratings of the game's own wall stay stronger.
    return true;
}

}  // namespace beyond
