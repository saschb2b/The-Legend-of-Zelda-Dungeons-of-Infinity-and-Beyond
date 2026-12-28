#include "view/storey_ruins.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "view/chance.h"
#include "view/corner_light.h"
#include "view/gleams.h"
#include "view/hall.h"
#include "view/modeller.h"
#include "view/openings.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Run = UpperStorey::Run;
using Taken = Ruins::Taken;

constexpr double kFar = std::numeric_limits<double>::infinity();
constexpr double kLong = Ruins::kLong, kTall = Ruins::kTall, kDeep = Ruins::kDeep;
constexpr int kCourses = 6, kLit = 4;           // as many as one ever sees of them, and in a room with a roof before they are lost in the dark
constexpr double kEnds = UpperStorey::kFades + 24;  // the walls at the sides end so much before the one in the south does

// Stone of the wall below, but as rough as a mason leaves it: what is smooth there has a skin, and this has not (wall_paint).
Paint rough_paint(PaintBox::Colour colour, double light, double foot) { return painted(colour, Matter::kStone, light, foot); }
Paint rough_paint(int kind, int tone, double light, double foot) { return rough_paint(PaintBox::of_wall(kind, tone), light, foot); }

// How far a place is from a stretch
double way_to(double from, double to, double place) { return std::max({from - place, place - to, 0.0}); }

double dice_of(const Run& run, int number, int course, int which) { return chance(static_cast<int>(run.at) * 7 + number, course * 31 + static_cast<int>(run.side), which); }

double smooth_dice(const Run& run, double place, double wide, int which) {
    const double on = place / wide, cell = std::floor(on);
    const int number = static_cast<int>(cell);
    return dice_of(run, number, 0, which) + (dice_of(run, number + 1, 0, which) - dice_of(run, number, 0, which)) * eased(on - cell);
}

// One of the walls
class Ruin {
public:
    Ruin(const Ruins& ruins, const Run& run, bool fine, std::vector<Corner>& to);
    void add(double from, double to) const;  // what stands between two places along it
    void find_tops(std::vector<Ruins::Top>& to) const;

private:
    struct Stone {
        double from = 0, to = 0;  // places in the room
        int number = 0;
        bool stands = false;
        double free = 0;          // so much of its top nothing lies on
        bool is_loose = false;    // nothing holds it at one end, and it has moved
        double broken = 0;        // so many pixels shorter is that than its foot, at its far end or, below 0, at its near one
        bool before = false, after = false;  // another one stands beside it
        double back = 0;          // so much further out of the room it stands
        double middle() const { return (from + to) / 2; }
    };
    using Course = std::vector<Stone>;

    // Along the wall to the right as one sees it from the room, out of it, and up from the crown
    Modeller model() const { return {space(), fine_, to_}; }
    ModelSpace space() const {
        ModelSpace space{};
        const bool north = is_north(), west = run_.side == WallFrame::kWest;
        space.corner = north ? Vector{0, run_.at, ruins_.crown} : Vector{run_.at, 0, ruins_.crown};
        space.right = north ? Vector{1, 0, 0} : Vector{0, west ? -1.0 : 1.0, 0};
        space.down = north ? Vector{0, 1, 0} : Vector{west ? 1.0 : -1.0, 0, 0};
        space.out = {0, 0, 1};
        return space;
    }
    bool is_north() const { return run_.side == WallFrame::kNorth; }
    double right_of(double place) const { return run_.side == WallFrame::kWest ? -place : place; }  // of a place in the room
    double dice(int number, int course, int which) const { return dice_of(run_, number, course, which); }
    Course lay(int number, const Course* below) const;
    void break_ends();
    void add_dark(const Course& course, double foot, double tall, double from, double to) const;
    void add_dark_tops(int number, double from, double to) const;
    Paint paint_of(const Stone& stone, int course) const;
    void put(const Stone& stone, int course) const;
    void grow_over(int number, double from, double to) const;
    void find_tops(int number, double from, double to, std::vector<Ruins::Top>& all) const;
    void put_broken(Modeller& body, double half, double high, double broken, const Stone& stone, int course, const Paint& paint) const;
    void strew(double from, double to, int number) const;

    const Ruins& ruins_;
    const Run& run_;
    const bool fine_;
    std::vector<Corner>& to_;
    std::vector<Course> courses_;
};

// A stone lies over the joint of two others, and on both of them.
Ruin::Course Ruin::lay(int number, const Course* below) const {
    constexpr double kMoves = 1.4;  // a joint
    // The corners belong to the wall in the north.
    const double beyond = is_north() ? kDeep : 0, first = run_.from - (run_.begins > 0 ? beyond : 0), last = run_.to + (run_.ends > 0 ? beyond : 0);
    const int count = std::max(static_cast<int>(std::lround((last - first) / kLong)), 1);
    const double wide = (last - first) / count;
    const bool moved = number % 2;
    const auto joint = [&](int i) { return i <= 0 ? first : i >= count + moved ? last : first + (i - (moved ? 0.5 : 0.0)) * wide + kMoves * (2 * dice(i, number, 403) - 1); };
    Course course;
    for (int i = 0; i < count + moved; i++) {
        Stone stone{joint(i), joint(i + 1), i, false, 0, 0, false, false, 0};
        stone.back = ruins_.pushed_back(run_, stone.middle());
        double carried = below ? 0 : 1;
        if (below) {
            for (const Stone& other : *below) carried += other.stands ? std::max(std::min(other.to, stone.to) - std::max(other.from, stone.from), 0.0) / (stone.to - stone.from) : 0;
        }
        constexpr double kCarried = 0.7;
        stone.stands = ruins_.left_of(run_, stone.middle()) > number + 0.5 && (carried > kCarried || ruins_.has_roof);
        course.push_back(stone);
    }
    // A few that are left alone would look like something that one can take or push, and no more like a wall. In a corner the other one goes on with them.
    const size_t least = ruins_.has_roof || !below ? 2 : is_north() ? 3 : 4;
    for (size_t i = 0; i < course.size(); i++) {
        const size_t begin = i;
        while (i < course.size() && course[i].stands) i++;
        const bool is_held = (begin == 0 && run_.begins > 0) || (i == course.size() && run_.ends > 0);
        for (size_t j = begin; j < i && i - begin < least && !is_held; j++) course[j].stands = false;
    }
    return course;
}

// Which of them have something beside or on them, and which have broken in two: at the end of a course often, and one that is left alone always.
void Ruin::break_ends() {
    constexpr double kLoose = 0.6, kOften = 0.6, kLeast = 0.42, kMost = 0.8, kCovered = 0.6, kShortest = 5, kTopLeft = 2.6;  // so long is what is left of one, and its top
    for (size_t i = 0; i < courses_.size(); i++) {
        Course& course = courses_[i];
        for (size_t j = 0; j < course.size(); j++) {
            Stone& stone = course[j];
            stone.before = j > 0 ? course[j - 1].stands : run_.begins > 0;  // In a corner the other wall holds it.
            stone.after = j + 1 < course.size() ? course[j + 1].stands : run_.ends > 0;
            double covered = 0;
            if (i + 1 < courses_.size()) {
                for (const Stone& other : courses_[i + 1]) covered += other.stands ? std::max(std::min(other.to, stone.to) - std::max(other.from, stone.from), 0.0) : 0;
            }
            stone.free = 1 - covered / (stone.to - stone.from);
            if (!stone.stands || (stone.before && stone.after) || stone.free < kCovered) continue;
            const bool is_alone = !stone.before && !stone.after;
            const int number = static_cast<int>(i);
            stone.is_loose = is_alone || dice(stone.number, number, 416) < kLoose;
            const double left = is_alone || dice(stone.number, number, 417) < kOften ? kLeast + (kMost - kLeast) * dice(stone.number, number, 418) : 1, gone = std::min((1 - left) * (stone.to - stone.from), std::max(stone.to - stone.from - kShortest, 0.0));
            const bool at_end = is_alone ? dice(stone.number, number, 420) < 0.5 : !stone.after;
            (at_end ? stone.to : stone.from) -= (at_end ? 1 : -1) * gone;
            stone.broken = (at_end ? 1 : -1) * std::min(1 + 2.4 * dice(stone.number, number, 419), std::max(stone.to - stone.from - kTopLeft, 0.0));
        }
    }
}

// The green of the wall below, one a little lighter than the other, and all darker towards their feet: as a mason has left them and a wood has kept them.
Paint Ruin::paint_of(const Stone& stone, int course) const {
    constexpr double kFoot = 0.62, kLeast = 0.86, kMore = 0.24, kDark = 0.55;
    const double light = kLeast + kMore * dice(stone.number, course, 431);
    return dice(stone.number, course, 404) < kDark ? rough_paint(ruins_.kind, 2, 0.94 * light, kFoot) : rough_paint(ruins_.kind, 3, 0.56 * light, kFoot);
}

// Wherever nothing lies on a course, over all of its stones that stand in one line. What is loose has nothing on it.
void Ruin::find_tops(int number, double from, double to, std::vector<Ruins::Top>& all) const {
    constexpr double kStep = 0.5, kSame = 0.1, kLeast = 3, kShorter = 1.3;  // is the top of one at an end (put_broken)
    const Course& course = courses_[static_cast<size_t>(number)];
    const auto is_covered = [&](double place) {
        if (number + 1 >= static_cast<int>(courses_.size())) return false;
        const Course& next = courses_[static_cast<size_t>(number) + 1];
        return std::any_of(next.begin(), next.end(), [&](const Stone& other) { return other.stands && place > other.from && place < other.to; });
    };
    Ruins::Top top{&run_, 0, 0, Ruins::foot_of(number + 1.0), 0};
    const auto finish = [&] {
        if (top.to - top.from > kLeast) all.push_back(top);
        top.from = top.to = 0;
    };
    for (const Stone& stone : course) {
        if (!stone.stands || stone.is_loose || stone.middle() < from || stone.middle() >= to) {
            finish();
            continue;
        }
        if (std::fabs(stone.back - top.back) > kSame) finish();
        top.back = stone.back;
        const double least = stone.from + (stone.before ? 0 : kShorter + 1.2 * std::max(-stone.broken, 0.0)), most = stone.to - (stone.after ? 0 : kShorter + 1.2 * std::max(stone.broken, 0.0));
        for (double place = least; place < most; place += kStep) {
            if (is_covered(place + kStep / 2)) finish();
            else top.from = top.to > top.from ? top.from : place, top.to = std::min(place + kStep, most);
        }
    }
    finish();
}

void Ruin::find_tops(std::vector<Ruins::Top>& to) const {
    for (size_t i = 0; i < courses_.size(); i++) find_tops(static_cast<int>(i), -kFar, kFar, to);
}

// Moss lies on them in cushions, no two of them alike, from one stone to the next and a little over their edge. It is dark between them, and beside them one sees the stones
// and their joints. From a wall at a side one sees little but its tops, so there it leaves more of them free.
void Ruin::grow_over(int number, double from, double to) const {
    constexpr double kSpills = 1, kWorn = 2.4, kWide = 17, kFlat = 0.86, kUp = 0.36, kLowUp = 0.2, kShade = 0.4, kWider = 1.5, kTurn = 6.28318530717959, kInside = 0.01;
    const double apart = fine_ ? 3.3 : 5, largest = fine_ ? 2.7 : 3.9, bare = is_north() ? 0.52 : 0.63;
    const int rows = fine_ ? 3 : 2;
    std::vector<Ruins::Top> all;
    find_tops(number, from, to, all);
    struct Cushion {
        Vector at;  // in the room
        double size, light, turn;
    };
    std::vector<Cushion> cushions;
    for (const Ruins::Top& top : all) {
        const double one = right_of(top.from), other = right_of(top.to), left = std::min(one, other), right = std::max(one, other);
        const int count = std::max(static_cast<int>(std::lround((right - left) / apart)), 1), first = static_cast<int>(std::floor(top.from)) * 8;
        for (int i = 0; i < count * rows; i++) {
            const auto roll = [&](int which) { return dice(first + i, number, which); };
            const double x = left + (right - left) * (i / rows + 0.1 + 0.8 * roll(441)) / count, across = (i % rows + 0.1 + 0.8 * roll(442)) / rows;
            const double more = smooth_dice(run_, right_of(x), kWide, 440 + number) + 0.3 * (roll(443) - 0.5) - bare;
            if (more < 0) continue;
            const double size = std::min(largest * (0.55 + 0.6 * roll(444)) * (0.6 + 0.4 * std::min(more / 0.1, 1.0)), 0.5 * (right - left));
            const double along = std::clamp(x, left + 0.8 * size, right - 0.8 * size), y = std::max(kSpills - top.back - (kDeep + kSpills) * across, 0.9 * size - top.back - (kDeep - kWorn));
            cushions.push_back({space().place({along, y, top.high - 0.15}), size, 0.78 + 0.24 * roll(445), kTurn * roll(446)});
        }
    }
    std::sort(cushions.begin(), cushions.end(), [](const Cushion& a, const Cushion& b) { return a.at.y < b.at.y; });
    const ShadePaint dusk = haze_of(PaintBox::kGreenDusk);
    for (const Cushion& one : cushions) {
        for (int i = 0; i < 4 && fine_; i++) {
            const double across = i % 2 ? 1 : -1, below = i / 2 ? 1 : -1;
            to_.push_back({static_cast<float>(one.at.x + kWider * one.size * across), static_cast<float>(one.at.y + kWider * one.size * below), static_cast<float>(one.at.z + 0.1),
                           body_colour(across, below, 255 * kShade, Matter::kShade), dusk.u, dusk.v});
        }
    }
    const ModelSpace room{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Modeller body(room, fine_, to_);
    for (const Cushion& one : cushions) {
        const Paint moss = painted(PaintBox::kWoodMoss, Matter::kGrass, one.light, 1);
        if (fine_) {
            body.surface(8, 1, moss, [&](double across, double below) {
                const double way = -kTurn * across, far = std::max(below, kInside), wide = one.size * far * (1 + 0.05 * std::sin(3 * way + one.turn));
                return one.at + Vector{wide * std::cos(way), kFlat * wide * std::sin(way), kUp * one.size * (1 - far * far)};
            });
        } else {  // with six corners, highest in the line between them
            body.surface(1, 2, moss, [&](double across, double below) {
                const double down = 2 * below - 1, wide = std::fabs(down) > 0.5 ? 0.5 : 1;
                return one.at + Vector{(2 * across - 1) * wide * one.size, kFlat * down * one.size, (1 - std::fabs(down)) * kLowUp * one.size};
            });
        }
    }
}

// All of them stand in one plane, with thin joints. Of one between two others one sees its front, and its top if nothing lies on it. At the end of a course it is a body of
// its own, and may lie loose.
void Ruin::put(const Stone& stone, int course) const {
    constexpr double kStandsOut = 0.12, kMoved = 0.3, kSinks = 0.7, kTurns = 0.05, kLeans = 0.06, kSame = 0.4;
    const bool joined = !fine_ && ruins_.has_roof;
    const auto joint = [&](int which, double more) { return joined ? 0.0 : 0.05 + more * dice(stone.number, course, which); };  // what this stone leaves free of one
    const auto around = [&](double most, int which) { return joined ? 0.0 : most * (2 * dice(stone.number, course, which) - 1); };
    const double turns = stone.is_loose ? kTurns * (2 * dice(stone.number, course, 408) - 1) : 0;
    // What is loose has moved back, or one would see it over the edge of the wall below.
    const double out = (stone.is_loose ? -kMoved * dice(stone.number, course, 405) - std::fabs(turns) * (stone.to - stone.from) / 2 : around(kStandsOut, 405)) - stone.back;
    const double left = std::min(right_of(stone.from), right_of(stone.to)) + joint(432, 0.14), right = std::max(right_of(stone.from), right_of(stone.to)) - joint(433, 0.14);
    const double foot = Ruins::foot_of(course), top = Ruins::foot_of(course + 1) - joint(434, 0.12);
    const Paint paint = paint_of(stone, course);
    const Modeller space = model();
    // Beside one that stands further back one sees its side as well.
    const bool is_in_line = std::fabs(ruins_.pushed_back(run_, stone.from - 5) - ruins_.pushed_back(run_, stone.to + 5)) < kSame;
    if ((is_in_line && (stone.free < 0.2 || (stone.before && stone.after))) || ruins_.has_roof) {
        // Its upper edge is chipped, at one end more than at the other.
        constexpr double kAside = 0.22, kForward = 0.16, kLeastGone = 0.25, kMostGone = 1.2;
        const double aside = around(kAside, 435), forward = around(kForward, 436);
        const double gone = fine_ ? kMostGone - kLeastGone : 0, least = fine_ ? kLeastGone : 0, one = top - least - gone * dice(stone.number, course, 437), other = top - least - gone * dice(stone.number, course, 438);
        // Where nothing lies on it any more it has sunk a little, to one side more than to the other, and its rear edge is weathered.
        constexpr double kSunk = 1.1, kDeeper = 1.5, kWorn = 1.9;
        const double bare = stone.free > 0.5 && !ruins_.has_roof ? 1 : 0;
        const auto between = [&](double across, double most, int which) { return bare * most * (dice(stone.number, course, which) * (1 - across) + dice(stone.number, course, which + 1) * across); };
        const auto edge = [&](double across) { return one + (other - one) * across - between(across, kSunk, 441); };
        const auto face = [&](double across, double high) { return Vector{left + (right - left) * across, out + aside * (2 * across - 1) + forward * (2 * (high - foot) / (top - foot) - 1), high}; };
        const auto rim = [&](double across) { const Vector high = face(across, top); return Vector{high.x, high.y - 0.6, top - between(across, kSunk, 441)}; };
        Paint worn = paint;
        worn.light = std::min(1.5 * paint.light, 1.0);
        Modeller front = space;
        const auto piece = [&](double from, double to) {
            const auto at = [&](double across) { return from + (to - from) * across; };
            if (stone.free > 0 && !ruins_.has_roof) {
                front.surface(1, 1, paint, [&](double across, double below) {
                    const double place = at(across);
                    return below < 0.5 ? Vector{rim(place).x, out - kDeep + between(place, kWorn, 443), top - between(place, kDeeper, 445)} : rim(place);
                });
            }
            // In a roofed corner the first course sits over the lip of the side wall. Otherwise a single bright end shows below the stone.
            const double middle = left + (right - left) * at(0.5);
            const bool over_end = ruins_.has_roof && course == 0 && is_north() && (middle < run_.from || middle > run_.to);
            const double bottom = over_end ? -UpperStorey::kBehind - 1.8 : foot;
            front.surface(1, 1, paint, [&](double across, double below) { return face(at(across), edge(at(across)) + (bottom - edge(at(across))) * below); });
            if (!fine_) return;
            front.surface(1, 1, worn, [&](double across, double below) { return below < 0.5 ? rim(at(across)) : face(at(across), edge(at(across))); });
        };
        // In a corner one part of it stands behind the wall at the side and one before the wall in the north, and each belongs to its own (UpperStorey).
        const double corner = is_north() ? ((left < run_.from ? run_.from : run_.to) - left) / (right - left) : 0;
        if (corner <= 0 || corner >= 1) return piece(0, 1);
        piece(0, corner);
        return piece(corner, 1);
    }
    // It has sunk to the side where nothing holds it.
    const bool west = run_.side == WallFrame::kWest, before = west ? stone.after : stone.before, after = west ? stone.before : stone.after;
    const double much = stone.is_loose ? dice(stone.number, course, 406) : 0, sinks = -kSinks * much, leans = before == after ? 0 : (after ? -1 : 1) * kLeans * much;
    const double middle = (left + right) / 2, half = (right - left) / 2;
    Modeller body = space.set({middle, out - kDeep / 2, foot}, {std::cos(turns) * std::cos(leans), std::sin(turns), -std::sin(leans)}, {-std::sin(turns), std::cos(turns), 0}, {std::sin(leans), 0, std::cos(leans)});
    // Where it has broken off its top is shorter than its foot.
    put_broken(body, half, top - foot + sinks, west ? -stone.broken : stone.broken, stone, course, paint);
}

// No corner of such a stone is as high or as far out as another one, least of all where it has broken off: at its right end, or below 0 at its left one.
void Ruin::put_broken(Modeller& body, double half, double high, double broken, const Stone& stone, int course, const Paint& paint) const {
    constexpr double kAside = 0.8, kHeld = 0.1, kRear = 2.1, kFront = 0.5, kLow = 1.3, kFalls = 0.34, kEdge = 0.55, kEdgeLow = 0.4;
    const bool is_west = run_.side == WallFrame::kWest;  // where a stone that comes after another one is to the left of it
    Vector rim[4];  // from the rear on the left around it
    for (int i = 0; i < 4; i++) {
        const bool is_right = i == 1 || i == 2, is_front = i >= 2;
        const double less = std::max(is_right ? broken : -broken, 0.0), own = dice(stone.number, course, 470 + i), other = dice(stone.number, course, 474 + i), third = dice(stone.number, course, 478 + i);
        const double x = half - ((is_right != is_west ? stone.after : stone.before) ? kHeld : kAside * own) - less * (0.7 + 0.5 * other), y = kDeep / 2 - (is_front ? kFront : kRear) * other;
        rim[i] = {is_right ? x : -x, is_front ? y : -y, high - kLow * third - kFalls * less};
    }
    const auto foot = [&](int i) { return Vector{i == 1 || i == 2 ? half : -half, i >= 2 ? kDeep / 2 : -kDeep / 2, 0}; };
    // Its upper edges are worn, and paler for that.
    const double inside = fine_ ? kEdge : 0;
    const auto top = [&](int i) { return Vector{rim[i].x + (i == 1 || i == 2 ? -inside : inside), rim[i].y + (i >= 2 ? -inside : inside), rim[i].z}; };
    const auto low = [&](int i) { return Vector{rim[i].x, rim[i].y, rim[i].z - (fine_ ? kEdgeLow : 0)}; };
    Paint worn = paint;
    worn.light = std::min(1.5 * paint.light, 1.0);
    const auto between = [](const Vector& a, const Vector& b, double part) { return a + (b - a) * part; };
    // Nobody sees it from behind. Of its ends one looks away, and what one sees of the rest lies over that.
    for (const int right : {1, 3, 2}) {
        const int left = (right + 1) % 4;
        if (right == 2) body.surface(1, 1, paint, [&](double across, double below) { return below < 0.5 ? between(top(0), top(1), across) : between(top(3), top(2), across); });
        body.surface(1, 1, paint, [&](double across, double below) { return below < 0.5 ? between(low(left), low(right), across) : between(foot(left), foot(right), across); });
        if (fine_) body.surface(1, 1, worn, [&](double across, double below) { return below < 0.5 ? between(top(left), top(right), across) : between(low(left), low(right), across); });
    }
}

// What has fallen down and still lies on the crown of the wall
void Ruin::strew(double from, double to, int number) const {
    constexpr double kLongest = 6.5, kShortest = 3.6;
    for (int i = 0; i < number; i++) {
        const int which = static_cast<int>(from) * 3 + i;
        const double half = (kShortest + (kLongest - kShortest) * dice(which, 9, 409)) / 2, deep = half * (0.62 + 0.3 * dice(which, 9, 410)), high = 1.5 * half * (0.6 + 0.4 * dice(which, 9, 411));
        const double place = from + (to - from) * (i + 0.2 + 0.6 * dice(which, 9, 412)) / number, turned = 3.1 * dice(which, 9, 413), leans = 0.35 * (2 * dice(which, 9, 414) - 1);
        const Paint paint = rough_paint(ruins_.kind, 2, 0.62 + 0.24 * dice(which, 9, 415), 0.6);
        const Vector right{std::cos(turned) * std::cos(leans), std::sin(turned) * std::cos(leans), std::sin(leans)}, out{-std::cos(turned) * std::sin(leans), -std::sin(turned) * std::sin(leans), std::cos(leans)};
        model().set({right_of(place), -1.5 - 5 * dice(which, 9, 416), 0}, right, {-std::sin(turned), std::cos(turned), 0}, out).tapered({-half, -deep, half, deep, -0.6}, {-half * 0.8, -deep * 0.8, half * 0.72, deep * 0.76, high}, 0.7, paint);
    }
}

Ruin::Ruin(const Ruins& ruins, const Run& run, bool fine, std::vector<Corner>& to) : ruins_(ruins), run_(run), fine_(fine), to_(to) {
    // Above a straight north wall the highest course is lost in the dark. At a bend it still hides the lip of the wall behind it.
    const bool clear = is_north() && run.begins > 0 && run.ends > 0;
    const int courses = ruins.has_roof ? kLit - int{!fine && clear} : kCourses;
    for (int i = 0; i < courses; i++) courses_.push_back(lay(i, i > 0 ? &courses_.back() : nullptr));
    if (!ruins.has_roof) break_ends();
}

// The dark between the stones of a course, in one piece for all that stand in one line. One that stands alone has no joint, and none of it looks out over a loose one.
void Ruin::add_dark(const Course& course, double foot, double tall, double from, double to) const {
    constexpr double kBehind = 0.9, kInside = 2.2, kSame = 0.1, kLoose = 0.2;
    Paint joint = wall_paint(ruins_.kind, 0, 0.5);
    joint.foot = 1;
    const auto stands = [&](size_t i) { return i < course.size() && course[i].stands; };
    const auto is_here = [&](size_t i) { return stands(i) && course[i].middle() >= from && course[i].middle() < to; };
    for (size_t i = 0; i < course.size(); i++) {
        if (!is_here(i)) continue;
        const size_t begin = i;
        while (is_here(i) && stands(i + 1) && std::fabs(course[i + 1].back - course[begin].back) < kSame) i++;  // up to the first stone after these: before that is a joint, too
        if (begin == i) continue;
        const bool is_loose = std::any_of(course.begin() + static_cast<std::ptrdiff_t>(begin), course.begin() + static_cast<std::ptrdiff_t>(i) + 1, [&](const Stone& stone) { return stone.free > kLoose; });
        const double one = right_of(course[begin].from + kInside), other = right_of(course[i].to - kInside), left = std::min(one, other), right = std::max(one, other), back = kBehind + course[begin].back, high = tall - (is_loose ? 2.4 : 1);
        model().surface(1, 1, joint, [&](double across, double below) { return Vector{left + (right - left) * across, -back, foot + high * (1 - below)}; });
    }
}

// And that between them as one sees it from above, where nothing lies on them any more
void Ruin::add_dark_tops(int number, double from, double to) const {
    constexpr double kUnder = 3.4, kAway = 0.9, kWorn = 3.2;  // lower than any corner of those that have broken off
    Paint joint = wall_paint(ruins_.kind, 0, 0.5);
    joint.foot = 1;
    std::vector<Ruins::Top> all;
    find_tops(number, from, to, all);
    for (const Ruins::Top& top : all) {
        const double one = right_of(top.from + kAway), other = right_of(top.to - kAway), left = std::min(one, other), right = std::max(one, other);
        model().surface(1, 1, joint, [&](double across, double below) { return Vector{left + (right - left) * across, -top.back - kAway - (kDeep - kWorn) * (1 - below), top.high - kUnder}; });
    }
}

void Ruin::add(double from, double to) const {
    const size_t first = to_.size();
    // In the lighter qualities the last course at a bend and the last two at the sides need only their shade.
    const size_t lit = is_north() ? kLit - 1 : kLit - 2;
    size_t shade_only = first;
    for (size_t i = 0; i < courses_.size(); i++) {
        const double foot = Ruins::foot_of(static_cast<double>(i));
        // Below a roof the stones meet edge to edge in the lighter qualities. No light can get through them.
        if (fine_ || !ruins_.has_roof) add_dark(courses_[i], foot, Ruins::foot_of(static_cast<double>(i) + 1) - foot, from, to);
        if (!ruins_.has_roof) add_dark_tops(static_cast<int>(i), from, to);
        for (const Stone& stone : courses_[i]) {
            if (stone.stands && stone.middle() >= from && stone.middle() < to) put(stone, static_cast<int>(i));
        }
        if (!ruins_.has_roof) grow_over(static_cast<int>(i), from, to);
        if (i + 1 == lit) shade_only = to_.size();
    }
    if (ruins_.has_roof) {
        // A little light reaches the joint at the crown. Above that the courses disappear into the roof.
        const auto left = [&](const Corner& corner, double begins) {
            const double up = static_cast<double>(corner.z) - ruins_.crown, down = run_.ends == 0 ? static_cast<double>(corner.y) - (run_.to - kEnds) : 0;
            const double along = is_north() ? static_cast<double>(corner.x) : static_cast<double>(corner.y);
            const double ends = is_north() ? eased(std::min(along - run_.from, run_.to - along) / kLong) : 1;
            return ends * (1 - eased((up / (kTall * kLit) - begins) / (1 - begins))) * (1 - eased((down / UpperStorey::kFades - begins) / (1 - begins)));
        };
        darken(to_, first, [&](const Corner& corner) { return 0.80 * left(corner, 0); });
        // The shade on the mortar used to fall on the stones too. Combine both layers when there is only one face.
        const size_t last = to_.size();
        cover_with_dark(to_, first, [&](const Corner& corner) {
            const double light = 0.86 * left(corner, -0.12);
            return 1 - (fine_ ? light : light * light);
        });
        if (!fine_) to_.erase(to_.begin() + static_cast<std::ptrdiff_t>(shade_only), to_.begin() + static_cast<std::ptrdiff_t>(last));
        return;
    }
    // Where the lowest course breaks off in the south
    for (size_t i = 0; !is_north() && i < courses_[0].size(); i++) {
        constexpr double kRubble = 9, kTree = 17;
        const Stone& stone = courses_[0][i];
        const bool goes_on = i + 1 < courses_[0].size() && courses_[0][i + 1].stands;
        const bool at_tree = std::any_of(ruins_.trees.begin(), ruins_.trees.end(), [&](const Ruins::Tree& tree) { return tree.is_on(run_) && std::fabs(tree.trunk - stone.to) < kTree; });
        if (stone.stands && !goes_on && !at_tree && stone.middle() >= from && stone.middle() < to) strew(stone.to + 1.5, stone.to + kRubble, 2);
    }
    if (ruins_.is_in_breach(run_) && ruins_.breach.middle() >= from && ruins_.breach.middle() < to) {
        constexpr double kNear = 13;
        strew(ruins_.breach.from - 2, ruins_.breach.from + kNear, 2);
        strew(ruins_.breach.to - kNear, ruins_.breach.to + 2, 2);
    }
}

}  // namespace

Ruins::Breach Ruins::roof_gap() const {
    if (!has_roof) return {};
    for (const Taken& one : bare) {
        if (one.side != WallFrame::kNorth) continue;
        for (const Run& run : runs) {
            if (one.is_on(run)) return {run.side, run.at, one.from, one.to};
        }
    }
    return {};
}

double Ruins::foot_of(double course) {
    constexpr double kFeet[kCourses + 1] = {0, 8.8, 15.2, 24.4, 31.4, 40.2, 48};
    const int at = std::clamp(static_cast<int>(course), 0, kCourses - 1);
    return kFeet[at] + (kFeet[at + 1] - kFeet[at]) * (course - at);
}

double Ruins::left_of(const Run& run, double place) const {
    constexpr double kLeast = 0.7, kMore = 2.8, kWave = 58, kCorner = 6.4, kFalls = 9.5, kRough = 1.3, kInside = 5;
    // Beside a floor that ends further in there is no wall below it.
    if (run.side != WallFrame::kNorth && plan.width > 0 && plan.tile_at(run.at + (run.side == WallFrame::kWest ? kInside : -kInside), place) != RoomPlan::kBuilt) return -1;
    if (has_roof) return kCourses;
    double high = kLeast + kMore * smooth_dice(run, place, kWave, 401);
    const double corner = std::min(run.begins > 0 ? place - run.from : kFar, run.ends > 0 ? run.to - place : kFar);
    high = std::max(high, kCorner - corner / kFalls + kRough * (smooth_dice(run, place, 11, 402) - 0.5));
    for (const Tree& tree : trees) {
        constexpr double kTrunk = 7, kSteep = 7.5;  // as wide to both sides as it is there
        if (tree.is_on(run)) high = std::min(high, 0.2 + way_to(tree.trunk - kTrunk, tree.trunk + kTrunk, place) / kSteep);
    }
    for (const Taken& one : bare) {
        constexpr double kSteep = 6;
        if (one.is_on(run)) high = std::min(high, 0.2 + way_to(one.from, one.to, place) / kSteep);
    }
    if (is_in_breach(run)) high = std::min(high, way_to(breach.from, breach.to, place) / 9);
    if (run.ends == 0) high = std::min(high, (run.to - kEnds - place) / kLong);
    return std::max(high, 0.0);
}

// Beyond the end of the field a few spots fall through the crown (in_wood in window_shaders.h).
constexpr double kSpots = 9;

// Before a wall in the north, wherever the field of light would lie there: a hole in the floor, or a wall that stands in the room
void Ruins::find_ground(const Walls& walls) {
    const auto tile_of = [](double place, double from) { return static_cast<int>(std::floor((place - from) / kTile)); };
    const Field lit = field();
    for (const Run& run : runs) {
        if (run.side != WallFrame::kNorth) continue;
        const int first = tile_of(run.at + lit.from, walls.y()), last = tile_of(run.at + lit.to, walls.y()), tips = tile_of(run.at + lit.to + kSpots, walls.y());
        for (int column = tile_of(run.from, walls.x()); column <= tile_of(run.to, walls.x()); column++) {
            bool is_pit = false, is_wall = false;
            for (int row = first; row <= tips; row++) {
                is_pit = is_pit || (walls.below() && walls.below()->tile(column, row).pit && walls.below()->tile(column, row).hole);
                is_wall = is_wall || (row < last && walls.kind(column, row) != Walls::kOpen);  // The light may well end at one.
            }
            if (is_pit || is_wall) taken.push_back({run.side, walls.x() + column * kTile, walls.x() + (column + 1) * kTile, is_pit ? Taken::kPit : Taken::kWall, run.at});
        }
    }
}

Ruins::Field Ruins::field() const {
    constexpr double kUnderCrown = 16;
    const Opening& opening = *opening_of(RoomWindow::kBreach);
    const double middle = crown - base - static_cast<double>(opening.shape.below), half = opening.shape.tall, steep = opening.steep();
    return {steep * (middle - half), steep * (middle + half) - kUnderCrown};
}

RoomWindow Ruins::sunlight() const {
    RoomWindow window;
    if (!breach.is_there()) return window;
    window.style = RoomWindow::kBreach;
    window.side = breach.side;
    window.sunny = true;
    window.lower = base < 0;
    window.boughs = static_cast<int8_t>(side_of_crown());
    window.middle = {breach.middle(), breach.at, crown - static_cast<double>(shape_of(window.style).below)};
    window.fallen = window.middle.z - base;
    window.along = {1, 0, 0};
    window.down = {0, 0, -1};
    window.out = {0, 1, 0};
    return window;
}

// As far as it can be from everything that is at the wall below, and rather in the middle of it. Over a torch only if there is no other place, and so it is before a wall
// that stands in the room, where the light would not lie in one piece.
void Ruins::find_breach() {
    constexpr double kCorner = 34, kStep = 2, kEnough = 40, kLess = 0.8;  // for each pixel of it that such a wall takes
    double most = 0;
    breach = {};
    if (has_roof) return;
    // The light falls slightly to the east. Even the soft edge of the furthest spot must land on stone.
    constexpr double kSoft = 1.5;
    const double east = (field().to + kSpots) * opening_of(RoomWindow::kBreach)->source.aside;
    for (const Run& run : runs) {
        if (run.side != WallFrame::kNorth) continue;
        // A little less wall can stand in a corner if the floor ends at a pit.
        const bool pit = std::any_of(taken.begin(), taken.end(), [&](const Taken& one) { return one.what == Taken::kPit && one.is_on(run); });
        const double corner = kCorner - (pit ? 6 : 0);
        for (double middle = run.from + corner + kBreach / 2; middle <= run.to - corner - kBreach / 2; middle += kStep) {
            double room = kEnough, soft = kEnough, lost = 0;
            for (const Taken& one : taken) {
                if (one.side != run.side || std::fabs(one.across - run.at) > kNear || one.what == Taken::kCrack) continue;
                if (one.what == Taken::kWall) {
                    lost += std::max(std::min(one.to, middle + kBreach / 2) - std::max(one.from, middle - kBreach / 2), 0.0);
                    continue;
                }
                const bool is_soft = one.what == Taken::kLight || one.what == Taken::kPillar;
                double& least = is_soft ? soft : room;
                const double margin = one.what == Taken::kPit ? kKeepsAway - kSoft - (middle < one.from ? east : 0) : 0;
                least = std::min(least, way_to(one.from, one.to, middle) - kBreach / 2 + margin);
            }
            if (room < kKeepsAway) continue;
            const double good = room + 0.25 * std::max(soft, -kBreach / 2) + 0.03 * std::min(middle - run.from, run.to - middle) + 60 - kLess * lost;
            if (good <= most) continue;
            most = good;
            breach = {run.side, run.at, middle - kBreach / 2, middle + kBreach / 2};
        }
    }
}

// In the picture the walls at the sides stand one behind the other from north to south, so there a tree comes after the stones north of it.
std::vector<Ruins::Piece> Ruins::pieces() const {
    constexpr double kWide = 80;
    std::vector<Piece> all;
    for (const Run& run : runs) {
        const auto lay = [&](double from, double to) {
            const double first = std::max(from, run.from), wide = std::min(to, run.to) - first;
            const int count = std::max(static_cast<int>(std::ceil(wide / kWide)), 1);
            for (int i = 0; i < count; i++) all.push_back({&run, i == 0 ? from : first + wide * i / count, i + 1 == count ? to : first + wide * (i + 1) / count, nullptr});
        };
        std::vector<const Tree*> here;
        for (const Tree& tree : trees) {
            if (tree.is_on(run)) here.push_back(&tree);
        }
        std::sort(here.begin(), here.end(), [](const Tree* a, const Tree* b) { return a->trunk < b->trunk; });
        double done = -kFar;
        for (const Tree* const tree : here) {
            const double until = run.side == WallFrame::kNorth ? kFar : tree->trunk;
            if (until > done) lay(done, until);
            all.push_back({&run, 0, 0, tree});
            done = until;
        }
        if (done < kFar) lay(done, kFar);
    }
    return all;
}

std::vector<Ruins::Top> Ruins::tops() const {
    std::vector<Top> all;
    std::vector<Corner> none;
    for (const Run& run : runs) Ruin(*this, run, true, none).find_tops(all);
    return all;
}

void Ruins::build(const Piece& piece, bool fine, std::vector<Corner>& to) const {
    if (piece.tree) return add_tree(*piece.tree, fine, to);
    Ruin(*this, *piece.run, fine, to).add(piece.from, piece.to);
}

namespace {

// What it is here, and half as wide
std::pair<Taken::What, double> taken_by(UpperStorey::Mark::What mark) {
    switch (mark) {
        case UpperStorey::Mark::kPillar: return {Taken::kPillar, 8};
        case UpperStorey::Mark::kLamp: return {Taken::kLight, 12};
        case UpperStorey::Mark::kRoots: return {Taken::kTree, 16};
        case UpperStorey::Mark::kCrack: return {Taken::kCrack, 8};
        default: return {Taken::kFirm, 20};
    }
}

}  // namespace

bool Ruins::has_crack(WallFrame::Side side, double at, double from, double to) const {
    return std::any_of(taken.begin(), taken.end(), [&](const Taken& one) { return one.what == Taken::kCrack && one.side == side && std::fabs(one.across - at) < kNear && one.from < to && one.to > from; });
}

Ruins Ruins::of(const StoreySite& site) {
    using Mark = UpperStorey::Mark;
    Ruins ruins;
    ruins.plan = RoomPlan::of(site.walls);
    ruins.runs = site.runs;
    ruins.base = site.walls.base();
    ruins.crown = ruins.base + site.walls.high();
    ruins.low = WallMass(site.walls).top();
    ruins.kind = site.kind;
    ruins.has_roof = site.is_dark;
    for (const Mark& mark : site.marks) {
        const auto [what, half] = taken_by(mark.what);
        const Taken one{mark.side, mark.at - half, mark.at + half, what, mark.across};
        if (std::any_of(site.runs.begin(), site.runs.end(), [&](const Run& run) { return one.is_on(run); })) ruins.taken.push_back(one);
        else if (what == Taken::kTree && !ruins.has_roof) {
            // Marks include curtains of other rooms. In the lighter qualities the grass above them and the bodies of this room share one mesh.
            // Keep the banks at the sides of a wide window, but do not plant the rest of the floor here as well.
            constexpr double kBeyond = 64;
            const bool north = mark.side == WallFrame::kNorth || mark.side == WallFrame::kSouth;
            const double x = north ? mark.at : mark.across, y = north ? mark.across : mark.at;
            const RoomPlan& plan = ruins.plan;
            if (site.fine || (x >= plan.x - kBeyond && x < plan.x + plan.width * kTile + kBeyond && y >= plan.y - kBeyond && y < plan.y + plan.height * kTile + kBeyond)) ruins.bare.push_back(one);
        }
    }
    ruins.find_ground(site.walls);
    ruins.find_breach();
    if (!ruins.has_roof) ruins.plant_trees(site.walls, site.dice);
    ruins.find_bare();
    return ruins;
}

// --- The line of the floor -------------------------------------------------------------------------------------------

namespace {

bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const Ruins ruins = Ruins::of(site);
    const std::vector<Ruins::Piece> pieces = ruins.pieces();
    const size_t at = static_cast<size_t>(part);
    if (at < pieces.size()) ruins.build(pieces[at], site.fine, to);
    return at + 1 < pieces.size();
}

WoodFloor wood_around(const StoreySite& site, const RoomPlan& plan) { return WoodFloor(plan, site.walls.base() + site.walls.high(), WallMass(site.walls).top()); }

// Below a roof there is solid stone. Otherwise it is the ground of the wood, one band after the other, and then what stands on that.
bool surround(const StoreySite& site, int part, std::vector<Corner>& to) {
    if (site.is_dark) return lay_slabs(site, part, to);
    const RoomPlan plan = RoomPlan::of(site.walls);
    const WoodFloor ground = wood_around(site, plan);
    if (part < ground.bands()) return ground.add_to(site.fine, to, part), true;
    constexpr double kFoot = Walls::kDeep * kTile;
    for (const Run& run : site.runs) {
        WallFrame frame(run.side, run.from, run.at + site.walls.lean() * kTile + UpperStorey::kBehind - kFoot, run.to - run.from, kFoot + kTile);
        if (run.side == WallFrame::kNorth && frame.hang(site.walls, frame.wide() / 2, kFoot)) return add_wood(ground, frame, site.dice, site.fine, part - ground.bands(), to);
    }
    return false;
}

// Below a roof their own stones close them. In the wood the ground goes up to their crown there, and nobody sees where they end.
void close(const StoreySite& site, std::vector<Corner>& to) {
    if (site.is_dark) return close_walls(site, to);
    const RoomPlan plan = RoomPlan::of(site.walls);
    wood_around(site, plan).add_at_ends(site.fine, to);
}

// It lies before their outer sides, too.
void outside(const StoreySite& site, std::vector<Corner>& to) {
    if (site.is_dark) back_walls(site, to);
}

// Where the bank meets the crown, lay the fallen stones after the seam of the bank.
void edge(const StoreySite& site, std::vector<Corner>& to) {
    if (site.is_dark) return edge_walls(site, to);
    const RoomPlan plan = RoomPlan::of(site.walls);
    const WoodFloor wood = wood_around(site, plan);
    // Where a high wall meets the low one the last stones have slipped into the bank. The highest still covers the cut edge.
    for (const WallMass::End& end : WallMass(site.walls).ends()) {
        for (const int way : {-1, 1}) {
            if (plan.tile(way < 0 ? end.last + 1 : end.first - 1, end.row) != RoomPlan::kLow) continue;
            const double edge = plan.x + (way < 0 ? end.last + 1 : end.first) * kTile;
            const double width = end.right - end.left;
            for (int i = 0; i < 5; i++) {
                const auto own = [&](int n) { return chance(end.first + i, end.row * way, 740 + n); };
                const double half = i < 2 ? width * 0.29 : 3.2 + 2.8 * own(1), deep = i < 2 ? 4 : 2 + 2 * own(2);
                const double x = edge + way * width * (i < 2 ? 0.24 + 0.48 * i : 0.16 + 0.7 * own(3)), y = end.at + (i < 2 ? 1 + 3 * own(9) : 7 + 7 * own(4));
                const double turn = (own(5) - 0.5) * (i < 2 ? 0.46 : 1.6), tilt = 0.12 + 0.3 * own(6);
                ModelSpace space{};
                const double top = 1.3 + own(7) * 2, rise = top * std::cos(tilt) + (deep - 0.6) * std::sin(tilt);
                space.corner = {x, y, std::min(i < 2 ? wood.crown() : wood.high_at(x, y), wood.crown() + 1 - rise)};
                space.right = {std::cos(turn), std::sin(turn), 0};
                space.down = {-std::sin(turn) * std::cos(tilt), std::cos(turn) * std::cos(tilt), -std::sin(tilt)};
                space.out = cross(space.right, space.down);
                Modeller stone(space, site.fine, to);
                stone.tapered({-half, -deep, half, deep, -3}, {-half + 0.6, -deep + 0.4, half - 0.5, deep - 0.6, top}, 0.7, rough_paint(site.kind, 2, 0.72 + 0.18 * own(8), 0.6));
            }
        }
    }
}

void bury(const StoreySite& site, std::vector<Corner>& to) {
    if (site.is_dark) return;
    const RoomPlan plan = RoomPlan::of(site.walls);
    wood_around(site, plan).add_over_ways(site.fine, to);
}

// In a long clearing the crowns on the far bank do not meet those over the breach. A branch still hangs over the ledge.
// The gap in the leaves runs a little to the east as it rises. Check the whole strip below, including the last spots and the drift to the side.
bool long_clearing(const Walls& walls, const RoomWindow& sun) {
    const auto tile = [](double place) { return static_cast<int>(std::floor(place / kTile)); };
    const double x = sun.middle.x - walls.x(), y = sun.middle.y - walls.y();
    constexpr double kWest = 32, kEast = 40, kLastSpot = 156, kFirstSpot = 27;
    const int first = tile(x - kWest), last = tile(x + kEast), south = tile(y + kLastSpot);
    for (int row = tile(y + kFirstSpot); row <= south; row++) {
        for (int column = first; column <= last; column++) {
            if (!walls.has(column, row) || walls.kind(column, row) != Walls::kOpen || (walls.below() && walls.below()->tile(column, row).pit)) return false;
        }
    }
    return true;
}

void open(const StoreySite& site, RoomWindows& to) {
    RoomWindow sun = Ruins::of(site).sunlight();
    if (sun.style == RoomWindow::kNone) return;
    if (long_clearing(site.walls, sun)) {
        sun.middle.z += 73;
        sun.fallen += 73;
        sun.down = {-0.08, 0, -1.35};
    }
    for (RoomWindow& window : to.all) window.sunny = false;  // The game has drawn hardly any here, and a room has one sun.
    to.all.push_back(sun);
    const Opening& opening = *opening_of(sun.style);
    to.down = opening.steep();
    to.across = to.down * opening.source.aside;
    to.near = opening.near();
}

// A little green daylight along one open joint. Draw it over all courses, so the end of one does not cut it off.
bool roof_light(const StoreySite& site, int, std::vector<Corner>& corners) {
    if (!site.is_dark) return false;
    const Ruins ruins = Ruins::of(site);
    const Ruins::Breach gap = ruins.roof_gap();
    if (!gap.is_there()) return false;
    const Vector at{gap.middle(), gap.at + 0.4, ruins.crown + 22};
    // More than two wall heights in from the edge the roof shelters even the stones beside the ivy.
    const double inside = gap.at - (site.walls.y() + kRim * kTile);
    if (inside > 2 * kWallHeight) add_gleam(corners, at + Vector{0, 0, 6}, {56, 0, 0}, {0, 0, 24}, PaintBox::kWoodMoss, 0.26, true);
    else {
        // Low and Medium only see the lamps at the corners. Sample across the joint, keeping one falloff over the whole width.
        constexpr double kHalf = 240, kLight = 0.66;
        const int strips = site.fine ? 1 : 12;
        const double half = kHalf / strips;
        for (int i = 0; i < strips; i++) {
            const size_t first = corners.size();
            add_gleam(corners, at + Vector{(2 * i + 1 - strips) * half, 0, 14}, {half, 0, 0}, {0, 0, 61}, PaintBox::kWoodMoss, kLight, true);
            if (site.fine) continue;
            for (size_t j = first; j < corners.size(); j++) {
                const double across = (static_cast<double>(corners[j].x) - at.x) / kHalf;
                corners[j].colour = body_colour(across, j - first < 2 ? 1 : -1, 255 * kLight, static_cast<int>(Matter::kShade) | kGleams | kLies);
            }
        }
    }
    add_gleam(corners, at, {37, 0, 2}, {0, 0, 18}, PaintBox::kWoodMoss, 0.06, true);
    add_gleam(corners, at + Vector{-7, 0, 1}, {12, 0, 0.5}, {0, 0, 1.6}, PaintBox::kLeafLight, 0.54, true);
    add_gleam(corners, at + Vector{1.5, 0, -2.5}, {-1.6, 0, 5}, {1.5, 0, 0}, PaintBox::kLeafLight, 0.48, true);
    add_gleam(corners, at + Vector{8, 0, -6.5}, {10, 0, -1}, {0, 0, 1.4}, PaintBox::kLeafLight, 0.39, true);
    return false;
}

void grow(const StoreySite& site, Planter& to) {
    const Ruins ruins = Ruins::of(site);
    const WoodFloor ground(ruins.plan, ruins.crown, ruins.low);
    ruins.grow(ground, WoodPlaces::of(ground, site.dice), site.fine, to);
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = surround;
    hall.close = close;
    hall.outside = outside;
    hall.edges = edge;
    hall.bury = bury;
    hall.raise = raise;
    hall.before = roof_light;
    hall.grow = grow;
    hall.is_broken = true;
    hall.open = open;
    hall.back = {0.004f, 0.005f, 0.004f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_ruins() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

}  // namespace beyond
