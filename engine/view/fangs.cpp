#include "view/fangs.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

#include "view/cells.h"
#include "view/openings.h"

namespace beyond {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

namespace {

double mix(double a, double b, double part) { return a + (b - a) * part; }

// Each row of them, and all others above are like the last one.
struct Size {
    double high, wide, out;
};
constexpr Size kSizes[] = {{19, 38, 4.0}, {24, 47, 5.3}, {31, 57, 6.8}, {36, 68, 7.8}};
constexpr double kFurthest = 1.14;  // so many times as far as the others of its row does a tip stand out, at the most
constexpr double kHangs = 0.32;  // so much of its height does a row hang over the one below, at the most

// So far the tips of a row may stand out. On the way to another hall an eye goes over a wall at a side so close that one which stands out further would hide the
// crown below (UpperStorey::kOver): for every pixel that it is higher it may come so much closer.
double most_out(const Size& size, double low, bool aside) {
    constexpr double kCloser = 0.055;
    return !aside ? size.out : std::min(size.out, (UpperStorey::kBehind + kCloser * (low + size.high / 2)) / kFurthest);
}

}  // namespace

double Cleft::top_of_light() { return static_cast<double>(shape_of(RoomWindow::kCleft).tall - shape_of(RoomWindow::kCleft).below); }

std::pair<double, double> Cleft::edges(double up) const {
    constexpr double kStep = 0.25, kWidest = 44, kGrows = 0.05;
    const Opening& opening = *opening_of(RoomWindow::kCleft);
    const double tall = static_cast<double>(opening.shape.tall), reach = static_cast<double>(opening.shape.half + opening.bend.sways);
    // Where its light is as wide as it gets, the cleft turns back the way it came, and grows a little.
    const double beyond = std::max(up - kWidest, 0.0), wider = beyond * kGrows, there = beyond > 0 ? std::fabs(kWidest - std::fmod(beyond, 2 * kWidest)) : up;
    const float down = static_cast<float>(std::clamp(-static_cast<double>(opening.shape.below) - there, 0.5 - tall, tall - 0.1));
    double left = reach, right = -reach;
    for (double aside = -reach; aside <= reach; aside += kStep) {
        if (opening.outside_of(static_cast<float>(aside), down) < 0) left = std::min(left, aside), right = std::max(right, aside);
    }
    const double middle = (left + right) / 2, half = beyond > 0 ? static_cast<double>(opening.shape.half) + wider : std::fabs(right - left) / 2;
    return {at + middle - half, at + middle + half};
}

double Cleft::light(double up) {
    const double part = std::clamp((up - 40) / (kTop - 40), 0.0, 1.0);
    return 1 - part * part * (3 - 2 * part);
}

std::optional<Cleft> find_cleft(const StoreySite& site) {
    constexpr double kNarrowest = 90, kFromEnd[] = {0.20, 0.40};  // of the wall
    constexpr double kBesideDoor = 36, kBesideMark = 20, kSameWall = 40;
    constexpr int kPlaces = 24;  // on each side
    const Run* longest = nullptr;
    for (const Run& run : site.runs) {
        const double wide = run.to - run.from;
        if (run.side == WallFrame::kNorth && wide > kNarrowest && (!longest || wide > longest->to - longest->from)) longest = &run;
    }
    if (!longest) return std::nullopt;
    // A recess can put one end of this wall over the middle of the room.
    const double middle = site.walls.x() + site.walls.width() * kTile / 2.0;
    const auto is_free = [&](double at) {
        if (std::fabs(at - middle) < kBesideAxis) return false;
        const auto near = [&](const Mark& mark) {
            const double beside = mark.what == Mark::kOpening || mark.what == Mark::kWindow ? kBesideDoor : kBesideMark;
            return mark.side == WallFrame::kNorth && std::fabs(mark.across - longest->at) < kSameWall && std::fabs(mark.at - at) < beside;
        };
        return std::none_of(site.marks.begin(), site.marks.end(), near) && std::none_of(site.cracks.begin(), site.cracks.end(), near);
    };
    const RockLots any(static_cast<int>(std::lround(longest->at)) * 8 + 5, site.dice);
    // By lot on one side of its middle, and only if there is no room on the other one
    for (const bool on_right : {any(0) < 0.5, any(0) >= 0.5}) {
        std::vector<double> free;
        for (int i = 0; i <= kPlaces; i++) {
            const double part = mix(kFromEnd[0], kFromEnd[1], static_cast<double>(i) / kPlaces), at = mix(longest->from, longest->to, on_right ? 1 - part : part);
            if (is_free(at)) free.push_back(at);
        }
        if (!free.empty()) return Cleft{free[static_cast<size_t>(any(1) * static_cast<double>(free.size()))], longest->at};
    }
    return std::nullopt;
}

namespace {

// Where the rocks of a row meet, from one end of its wall to the other.
class Joints {
public:
    // Every second row has half a rock at both of its ends.
    Joints(const Run& run, double wide, bool shifted, const RockLots& any) {
        constexpr double kUneven = 0.24;
        const int whole = std::max(static_cast<int>(std::lround((run.to - run.from) / wide)), 1), count = whole + shifted;
        wide_ = (run.to - run.from) / whole;
        for (int i = 0; i <= count; i++) places_.push_back(i <= 0 ? run.from : i >= count ? run.to : run.from + (i - (shifted ? 0.5 : 0.0) + any.around(i, kUneven)) * wide_);
    }
    double wide() const { return wide_; }
    int count() const { return static_cast<int>(places_.size()) - 1; }  // of rocks
    double operator[](int which) const { return places_[static_cast<size_t>(which)]; }

    // The nearest of these parts in two at the cleft, and the others make room for that. Says which rock is not there now.
    int part(double left, double right) {
        const double middle = (left + right) / 2;
        const int which = nearest(middle);
        if (which < 1) return -1;
        move(which, middle - places_[static_cast<size_t>(which)]);
        places_[static_cast<size_t>(which)] = left;
        places_.insert(places_.begin() + which + 1, right);
        return fixed_ = which;
    }
    // None ends right over the end of one below.
    void keep_beside(const std::vector<Fang>& below) {
        constexpr double kBeside = 0.16;
        const double least = kBeside * wide_;
        for (int i = 1; i < count(); i++) {
            if (fixed_ >= 0 && (i == fixed_ || i == fixed_ + 1)) continue;
            double& at = places_[static_cast<size_t>(i)];
            for (size_t k = 1; k < below.size(); k++) {
                const double aside = at - below[k].from;
                if (std::fabs(aside) >= least) continue;
                at += (aside < 0 ? -1 : 1) * least - aside;
                break;
            }
        }
    }

private:
    // Of those inside of the wall
    int nearest(double place) const {
        int best = -1;
        for (int i = 1; i < count(); i++) {
            if (best < 0 || std::fabs(places_[static_cast<size_t>(i)] - place) < std::fabs(places_[static_cast<size_t>(best)] - place)) best = i;
        }
        return best;
    }
    void move(int which, double way) {
        constexpr double kAlong = 3;
        for (int i = 1; i < count(); i++) places_[static_cast<size_t>(i)] += way * std::max(1 - std::max(std::abs(i - which) - 0.5, 0.0) / kAlong, 0.0);
    }

    std::vector<double> places_;
    double wide_ = 0;
    int fixed_ = -1;
};

// Two of them that lean away from each other or towards each other by as much are one thing with two wings.
void keep_from_mirroring(const Fang& before, Fang& fang, double high) {
    constexpr double kAlike = 0.16, kFlat = 0.03, kAsWide = 0.25;
    const double wide = before.to - before.from, own = fang.to - fang.from;
    const bool leans = before.slant * fang.slant < 0 && std::fabs(before.slant) > kFlat * high && std::fabs(before.slant + fang.slant) < kAlike * high;
    if (before.missing || !leans || std::fabs(wide - own) > kAsWide * std::max(wide, own)) return;
    // The way the other one leans, and less, and it stands a little higher or lower.
    const double beside = fang.top - before.top;
    fang.slant *= -0.45;
    if (std::fabs(beside) < kAlike * high) fang.top = before.top + (beside < 0 ? -1 : 1) * kAlike * high;
}

}  // namespace

std::optional<Cleft> cleft_in(const StoreySite& site, const Run& run) {
    std::optional<Cleft> cleft = find_cleft(site);
    if (cleft && (run.side != WallFrame::kNorth || run.at != cleft->across || cleft->at < run.from || cleft->at > run.to)) cleft.reset();
    return cleft;
}

std::vector<FangRow> lay_fangs(const StoreySite& site, const Run& run) {
    constexpr double kNearDoor = 8;
    constexpr double kFilled = 0.62, kDeepest = 100;  // so many gaps have a smaller one in them, and higher up nobody sees that
    const double top = UpperStorey::kHigh - site.walls.base() - site.walls.high();
    const std::optional<Cleft> cleft = cleft_in(site, run);
    std::vector<FangRow> rows;
    double low = 0;
    for (int number = 0; low < top; number++) {
        const Size& size = kSizes[std::min(number, static_cast<int>(std::size(kSizes)) - 1)];
        FangRow row;
        row.low = low;
        row.high = low + size.high;
        const int seed = (static_cast<int>(std::lround(run.at)) * 4 + run.side) * 16 + number;
        const RockLots any(seed, site.dice);
        Joints joints(run, size.wide, number % 2 != 0, any);
        int gap = -1;  // where the cleft goes up through this row
        if (cleft && row.low < Cleft::kTop) {
            const auto [left, right] = cleft->edges(row.high);
            gap = joints.part(left, right);
        }
        if (number) joints.keep_beside(rows.back().fangs);
        const int count = joints.count();
        const double wide = joints.wide();
        for (int i = 0; i < count; i++) {
            Fang fang;
            fang.from = joints[i];
            fang.to = joints[i + 1];
            fang.seed = seed * 64 + i;
            const RockLots own(fang.seed, site.dice);
            const double large = std::clamp((fang.to - fang.from) / wide, 0.6, 1.2);
            // No ledge is level: a slow wave goes along the wall, and each has its own height.
            const double wave = std::sin((fang.from + fang.to) * 0.5 * 0.031 + any(90) * 6.3) * 0.12;
            fang.top = row.high + (wave + own.around(20, 0.11)) * size.high;
            fang.slant = own.around(25, 0.14) * size.high;
            // Above the ledge the first ones end before they get there. Of the others every third is a short one.
            const bool is_short = own(26) < 0.34;
            fang.foot = number ? row.low - size.high * (is_short ? mix(-0.12, 0.08, own(21)) : mix(0.05, kHangs, own(21)) * mix(0.8, 1, large)) : mix(0.2, 3.8, own(24));
            // In the north that also goes for those in the corners, which belong to the walls at the sides as well.
            const double furthest = most_out(size, row.low, run.side != WallFrame::kNorth || i == 0 || i + 1 == count);
            fang.out = std::min(furthest * mix(0.80, kFurthest, own(22)) * mix(0.85, 1, large), FangRow::kMostOut);
            const bool inside = i > 0 && i + 1 < count;
            fang.beside = gap < 0 ? 0 : i == gap - 1 ? 1 : i == gap + 1 ? -1 : 0;
            fang.missing = i == gap;
            for (const Mark& mark : site.marks) {
                const bool is_door = number == 0 && mark.what == Mark::kOpening && mark.side == run.side && std::fabs(mark.across - run.at) < 30;
                if (is_door && mark.at > fang.from - kNearDoor && mark.at < fang.to + kNearDoor && inside && gap != i - 1 && gap != i + 1) fang.missing = true;
            }
            if (inside && !fang.missing) keep_from_mirroring(row.fangs.back(), fang, size.high);
            row.fangs.push_back(fang);
        }
        // In the gaps between two of them others stand further back, but not in every one, and on the ledge never in two that follow each other: there one sees deep into
        // the rock.
        size_t filled = 0;
        for (size_t i = 1; i < row.fangs.size() && low < kDeepest; i++) {
            const Fang &before = row.fangs[i - 1], &after = row.fangs[i];
            const RockLots own(after.seed + 32, site.dice);
            if (before.missing || after.missing || own(1) > kFilled || (number == 0 && filled && filled + 1 == i)) continue;
            filled = i;
            const double at = after.from + own.around(2, 0.1) * wide, half = wide * mix(0.20, 0.34, own(3)) * (number ? 1 : 1.3), high = size.high * mix(0.45, 0.75, own(4));
            Fang small;
            small.from = std::max(at - half, before.from);
            small.to = std::min(at + half, after.to);
            small.seed = after.seed + 32;
            // Those of the first row stand on the ledge.
            if (number == 0) {
                small.top = size.high * mix(0.30, 0.62, own(5));
                small.out = mix(1.2, 2.8, own(6));
            } else {
                small.top = std::min(before.top, after.top) - size.high * mix(0.22, 0.45, own(5));
                small.foot = std::max(small.top - high, row.low - 0.4 * size.high);
                small.out = most_out(size, row.low, run.side != WallFrame::kNorth) * mix(0.30, 0.55, own(6));
            }
            if (small.top - small.foot > 3) row.behind.push_back(small);
        }
        rows.push_back(row);
        low = row.high;
    }
    return rows;
}

}  // namespace beyond
