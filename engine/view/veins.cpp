#include "view/veins.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/ground_styles.h"
#include "view/wall_mass.h"

namespace beyond {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

namespace {

double mix(double a, double b, double part) { return a + (b - a) * part; }
double smooth(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// None behind the low wall in the south, where all is lost in the dark, and only little of their light
double end_of(const StoreySite& site, const Run& run) {
    constexpr double kBefore = 0.6;
    return run.side == WallFrame::kNorth ? run.to : std::min(run.to, WallMass(site.walls).south() - kBefore * Vein::kReach);
}

// Along a wall
struct Part {
    double from, to;
};
// A line of light right over something says: here. So there is none in the middle of a room or of a wall, nor over a door, a post, a lamp or a crack that the game has drawn
// there. The same stretches stay bare even after a secret is found.
std::vector<Part> what_they_would_point_at(const StoreySite& site, const Run& run, double end) {
    constexpr double kOfOwn = 0.12, kSameWall = 40, kBesideOpening = 26, kBesidePost = 14, kBesideCrack = 18;
    std::vector<Part> all;
    const auto beside = [&](double at, double far) { all.push_back({at - far, at + far}); };
    const double wide = end - run.from;
    beside(run.from + wide / 2, std::min(kBesideAxis, kOfOwn * wide));
    if (run.side == WallFrame::kNorth) beside(site.walls.x() + site.walls.width() * kTile / 2.0, kBesideAxis);
    const auto is_here = [&](const Mark& mark) { return mark.side == run.side && std::fabs(mark.across - run.at) < kSameWall; };
    for (const Mark& mark : site.marks) {
        if (is_here(mark) && mark.what != Mark::kNothing) beside(mark.at, mark.what == Mark::kOpening || mark.what == Mark::kWindow ? kBesideOpening : kBesidePost);
    }
    for (const Mark& crack : site.cracks) {
        if (is_here(crack)) beside(crack.at, kBesideCrack);
    }
    return all;
}

// Where another wall stands further in, its rocks and the dark behind them hide more or less of this one, as the camera goes. In the north that is what is right behind it, at
// a side all that is north of where it begins, because from there one looks along the wall.
std::vector<Part> behind_others(const StoreySite& site, const Run& run) {
    constexpr double kLeastIn = 4, kMostIn = 128, kOfRocks = 8, kBeside = 0.6, kNorthOfIt = 2.5;  // the last two: for each pixel that it stands further in
    const bool is_north = run.side == WallFrame::kNorth;
    std::vector<Part> all;
    for (const Run& other : site.runs) {
        const double in = run.side == WallFrame::kEast ? run.at - other.at : other.at - run.at;
        if (other.side != run.side || in < kLeastIn || in > kMostIn) continue;
        all.push_back({other.from - kOfRocks - in * (is_north ? kBeside : kNorthOfIt), other.to + kOfRocks + (is_north ? in * kBeside : 0)});
    }
    return all;
}

// A side is seen almost end on. There the break climbs through three beds, running north as it rises so that no fold hides the one behind it.
// Only the deep part is open to the fire. A thinner branch leaves it along the grain of one of the beds.
void climb(double left, double length, bool west, const RockLots& any, Veins& veins) {
    constexpr int kParts = 9;
    const int fork = 3 + static_cast<int>(any(6) * 3);
    const double deepest = mix(0.42, 0.58, any(7));
    Vein::End first, last, root;
    for (int i = 0; i <= kParts; i++) {
        const int seed = 10 + i * 6;
        const double part = (i + (i && i < kParts ? any.around(seed, 0.38) : 0)) / kParts;
        const double x = west ? -left - length * (1 - part) : left + length * part;
        const double rise = (i + (i && i < kParts ? any.around(seed + 1, 0.45) : 0)) / kParts;
        const double up = mix(14, 54, west ? rise : 1 - rise);
        const double open = smooth(1 - std::fabs(part - deepest) * 2.8);
        const double deep = mix(0.96, -0.85, open) + any.around(seed + 2, 0.92);
        const double taper = smooth(5 * std::min(part, 1 - part));
        const Vein::End end{{x, deep, up}, 0.07 + taper * (0.32 + open * mix(0.58, 0.95, any(seed + 3))), 0.12 + taper * (0.17 + open * 0.69)};
        if (i) veins.pieces.push_back({last, end});
        else first = end;
        if (i == fork) root = end;
        last = end;
    }
    veins.light.push_back({first.at, last.at});
    const double way = any(8) < 0.5 ? -1 : 1;
    const double to = west ? -left : left + length;
    const double along = (way > 0 ? to - root.at.x : to - length - root.at.x) * 0.84;
    const double rise = (west ? -way : way) * mix(3.5, 6, any(9));
    last = {root.at, 0.56, 0.58};
    for (int i = 1; i <= 4; i++) {
        const double part = i * 0.25;
        const Vector at = root.at + Vector{along * part, (west ? way : -way) * 2.8 * part + any.around(80 + i, 0.56), rise * part + any.around(90 + i, 1.1)};
        const Vein::End end{at, 0.07 + 0.54 * (1 - part), mix(0.58, 0.08, part)};
        veins.pieces.push_back({last, end});
        last = end;
    }
}

// In the north the seam follows the foot of a layer. Its two edges are made together so that even a sharp turn has no gap in it.
void split(Part place, const Run& run, const RockLots& any, Veins& veins) {
    const double length = std::min(place.to - place.from, mix(32, 54, any(1)));
    const double left = mix(place.from, place.to - length, any(2));
    if (run.side != WallFrame::kNorth) return climb(left, length, run.side == WallFrame::kWest, any, veins);
    const int count = std::max(5, static_cast<int>(std::lround(length / 3.8)));
    const double tilt = any.around(3, 3.2);
    Vein::End last, first;
    for (int i = 0; i <= count; i++) {
        const int seed = 10 + i * 6;
        const double part = (i + (i && i < count ? any.around(seed, 0.28) : 0)) / count;
        const double x = left + length * part;
        const double up = 5.4 + (part - 0.5) * tilt + 1.65 * std::sin(part * 7.1 + 6.28 * any(4)) + any.around(seed + 1, 1.3);
        const double full = smooth(std::min(part, 1 - part) * 5);
        const double deep = 1.3 + any.around(seed + 2, 0.24);
        const Vein::End end{{x, deep, up}, 0.07 + full * mix(0.70, 1.27, any(seed + 3)), mix(0.30, 1, full) * mix(0.76, 1, any(seed + 4))};
        if (i) veins.pieces.push_back({last, end});
        else first = end;
        last = end;
    }
    veins.light.push_back({first.at, last.at});
}

}  // namespace

bool Vein::is_hot(const StoreySite& site) { return site.ground == GroundStyle::kVeined; }

// One in a stretch of bare stone, with room between them even where several stretches would do.
Veins lay_veins(const StoreySite& site, const Run& run) {
    constexpr double kLeast = 12, kApart = 74;
    const bool north = run.side == WallFrame::kNorth;
    // Seen along a side, the return at the corner can hide all but a dot of the line.
    const double kCorner = north ? 10 : 16, end = end_of(site, run);
    std::vector<Part> closed = what_they_would_point_at(site, run, end);
    const auto behind = behind_others(site, run);
    closed.insert(closed.end(), behind.begin(), behind.end());
    if (const auto cleft = cleft_in(site, run)) closed.push_back({cleft->at - 11, cleft->at + 11});
    for (const Mark& mark : site.taken) {
        if (mark.side == run.side && mark.across == run.at) closed.push_back({mark.at - 5, mark.at + 5});
    }
    closed.push_back({end - kCorner, end});
    std::sort(closed.begin(), closed.end(), [](Part a, Part b) { return a.from < b.from; });
    std::vector<Part> open;
    double from = run.from + kCorner;
    for (const Part& part : closed) {
        if (std::min(part.from, end - kCorner) >= from + kLeast) open.push_back({from, std::min(part.from, end - kCorner)});
        from = std::max(from, part.to);
        if (from >= end - kCorner - kLeast) break;
    }
    const int seed = static_cast<int>(std::lround(run.at)) * 4 + run.side;
    const int count = north ? (end - run.from > 256 ? 2 : 1) : std::max(1, static_cast<int>(std::lround((end - run.from) / 210)));
    Veins veins;
    for (int i = 0; i < count; i++) {
        const RockLots any(seed * 64 + i, site.dice);
        const double middle = mix(run.from, end, (i + 0.5 + any.around(5, 0.18)) / count);
        Part best{};
        double score = 0;
        for (const Part& part : open) {
            const Part here{std::max(part.from, middle - 108), std::min(part.to, middle + 108)};
            if (here.to - here.from < kLeast) continue;
            const double value = std::min(here.to - here.from, 50.0) / (1 + std::fabs((here.from + here.to) / 2 - middle) * 0.02);
            if (value > score) score = value, best = here;
        }
        if (score == 0) continue;
        split(best, run, any, veins);
        const double last = run.side == WallFrame::kWest ? -veins.light.back().from.x : veins.light.back().to.x;
        for (Part& part : open) part.from = std::max(part.from, last + kApart);
    }
    return veins;
}

double near_veins(const std::vector<Veins::Stretch>& light, const Vector& at, const Vector& facing) {
    double most = 0;
    for (const Veins::Stretch& one : light) {
        const Vector way = one.to - one.from, from = at - one.from;
        const double part = std::clamp(dot(from, way) / std::max(dot(way, way), 1e-6), 0.0, 1.0);
        const Vector to_it = way * part - from;
        const double square = dot(to_it, to_it);
        if (square >= Vein::kReach * Vein::kReach) continue;
        const double far = std::sqrt(square), left = 1 - far / Vein::kReach, turned = far < 0.5 ? 1 : std::clamp(0.35 + 0.65 * dot(facing, to_it) / far, 0.0, 1.0);
        most = std::max(most, left * left * turned);
    }
    return most;
}

}  // namespace beyond
