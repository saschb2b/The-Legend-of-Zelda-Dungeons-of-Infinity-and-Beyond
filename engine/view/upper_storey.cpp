#include "view/upper_storey.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/corner_light.h"
#include "view/floor_edges.h"
#include "view/hall.h"
#include "view/wall_mass.h"

namespace beyond {

using Run = UpperStorey::Run;
using Bay = UpperStorey::Bay;
using Mark = UpperStorey::Mark;

StoreySite::StoreySite(const Walls& given, std::vector<Mark> what, int wall_kind) : walls(given), runs(find_upper_runs(given)), marks(std::move(what)), kind(wall_kind) {}

// In every column the first row on which somebody can stand has the wall behind it. Behind a pier that juts into the room the wall goes on, because one sees more of it
// past the end of what rises on that. A side has it beyond the row that reaches out furthest so far: a wall further in would hide what lies behind that in the picture.
std::vector<Run> find_upper_runs(const Walls& walls) {
    const FloorEdges edges(walls);
    constexpr int kNone = FloorEdges::kNone;
    const int width = walls.width(), last = edges.last;
    const double back = walls.lean() * kTile + UpperStorey::kBehind, aside = walls.lean_aside() * kTile + UpperStorey::kBehind;
    const auto x_of = [&](int column) { return walls.x() + column * kTile; };
    const auto y_of = [&](int row) { return walls.y() + row * kTile; };
    const auto first_of = [&](int column) { return column < 0 || column >= width ? kNone : edges.north[static_cast<size_t>(column)]; };
    // So many columns it goes on behind those from this one on that stand further in. Where no floor follows behind these a wall at the side closes it.
    const auto behind = [&](int column, int step, int row) {
        constexpr double kPast = 0.75;  // of how much further in they stand. No eye sees more of it
        const size_t line = static_cast<size_t>(row);
        if (step > 0 ? width - edges.east[line] <= column : edges.west[line] > column) return 0;
        int count = 0;
        for (double needed = 0;; count++) {
            const int next = first_of(column + step * count);
            if (next == kNone || next <= row) break;
            needed = std::max(needed, aside + kPast * (next - row) * kTile);
            if (count * kTile >= needed) break;
        }
        return count;
    };
    struct Stretch {
        int row, from, to;
        double begins, ends;
    };
    std::vector<Stretch> stretches;
    for (int column = 0; column < width;) {
        const int begin = column, row = first_of(column);
        while (column < width && first_of(column) == row) column++;
        if (row == kNone) continue;
        const int west = behind(begin - 1, -1, row), east = behind(column, 1, row);
        // In a corner it goes on to the wall at the side, and around one it ends before that.
        const auto end_at = [&](int beside, bool is_behind) { return first_of(beside) < row ? -1.0 : is_behind && first_of(beside) != kNone ? 0.0 : 1.0; };
        const Stretch here{row, begin - west, column + east, end_at(begin - west - 1, west > 0), end_at(column + east, east > 0)};
        // Two that meet behind one are one.
        const auto same = std::find_if(stretches.begin(), stretches.end(), [&](const Stretch& other) { return other.row == row && other.to >= here.from; });
        if (same == stretches.end()) stretches.push_back(here);
        else same->to = here.to, same->ends = here.ends;
    }
    // Those that stand further in come later.
    std::stable_sort(stretches.begin(), stretches.end(), [](const Stretch& a, const Stretch& b) { return a.row < b.row; });
    std::vector<Run> runs;
    for (const Stretch& stretch : stretches) {
        const Run run{WallFrame::kNorth, y_of(stretch.row) - back, x_of(stretch.from) - stretch.begins * aside, x_of(stretch.to) + stretch.ends * aside, stretch.begins, stretch.ends};
        if (run.to - run.from > UpperStorey::kNarrowest) runs.push_back(run);
    }
    for (const bool east : {false, true}) {
        int now = kNone;
        for (int row = 0; row <= last; row++) {
            const int edge = (east ? edges.east : edges.west)[static_cast<size_t>(row)];
            if (edge >= now) continue;
            const double from = y_of(row) - back;
            if (now != kNone) runs.back().to = from, runs.back().ends = -1;
            now = edge;
            runs.push_back({east ? WallFrame::kEast : WallFrame::kWest, east ? x_of(width - edge) + aside : x_of(edge) - aside, from, y_of(last + 1) + UpperStorey::kFades, 1, 0});
        }
    }
    return runs;
}

std::vector<Bay> lay_bays(const Run& run, const std::vector<Mark>& marks, const UpperStorey::Rhythm& rhythm) {
    constexpr double kNear = 30, kCorner = 7;
    constexpr double kMoves = 9;  // so far from where it would be a column goes to stand on a pilaster beside a window or a door
    const auto is_there = [&](const Mark& mark) { return mark.at > run.from + kCorner && mark.at < run.to - kCorner; };
    std::vector<Mark> on;
    for (const Mark& mark : marks) {
        if (mark.what == Mark::kLamp && !rhythm.over_lamps) continue;
        if (mark.side == run.side && std::fabs(mark.across - run.at) < kNear && is_there(mark)) on.push_back(mark);
    }
    const WallFrame::Side opposite = run.side == WallFrame::kWest ? WallFrame::kEast : WallFrame::kWest;
    if (run.side != WallFrame::kNorth && on.empty()) {
        for (const Mark& mark : marks) {
            if (mark.side == opposite && mark.what == Mark::kPillar && is_there(mark)) on.push_back(mark);
        }
    }
    if (on.empty()) on.push_back({run.side, (run.from + run.to) / 2, run.at, Mark::kNothing});
    // The more important ones first. One that is too close to them has nothing over it.
    std::stable_sort(on.begin(), on.end(), [](const Mark& a, const Mark& b) { return a.what > b.what; });
    std::vector<Bay> taken;
    for (const Mark& mark : on) {
        const bool pillar = mark.what == Mark::kPillar;
        const double half = pillar ? 0 : (mark.what == Mark::kWindow ? rhythm.window : rhythm.wide) / 2;
        double* near = nullptr;
        for (Bay& bay : taken) {
            const bool has_room = pillar && bay.to > bay.from && std::fabs(bay.middle - mark.at) > (bay.over == Mark::kWindow ? rhythm.pane : rhythm.niche) + rhythm.pier;
            for (double* const edge : {&bay.from, &bay.to}) near = has_room && std::fabs(*edge - mark.at) < kMoves ? edge : near;
        }
        if (near) *near = mark.at;
        if (near) continue;
        const Bay bay{mark.at - half, mark.at + half, mark.at, mark.what};
        const bool is_free = std::all_of(taken.begin(), taken.end(), [&](const Bay& other) { return bay.from >= other.to + rhythm.least || bay.to <= other.from - rhythm.least || std::fabs(bay.from - other.to) < 0.5 || std::fabs(bay.to - other.from) < 0.5; });
        if (is_free) taken.push_back(bay);
    }
    std::sort(taken.begin(), taken.end(), [](const Bay& a, const Bay& b) { return a.from < b.from; });
    const auto plain = [](double from, double to) { return Bay{from, to, (from + to) / 2, Mark::kNothing}; };
    std::vector<Bay> bays;
    for (double at = taken.front().from; at - rhythm.wide > run.from + kCorner; at -= rhythm.wide) bays.insert(bays.begin(), plain(at - rhythm.wide, at));
    for (size_t i = 0; i < taken.size(); i++) {
        if (taken[i].to > taken[i].from) bays.push_back(taken[i]);
        if (i + 1 == taken.size()) break;
        // Between two pilasters the others halve the distance, once or twice.
        const double from = taken[i].to, way = taken[i + 1].from - from, parts = std::max(way / rhythm.wide, 1.0);
        const bool are_pillars = taken[i].to == taken[i].from && taken[i + 1].to == taken[i + 1].from;
        const int count = way < 0.5 ? 0 : are_pillars ? 1 << std::lround(std::log2(parts)) : static_cast<int>(std::lround(parts));
        for (int j = 0; j < count; j++) bays.push_back(plain(from + way * j / count, from + way * (j + 1) / count));
    }
    for (double at = taken.back().to; at + rhythm.wide < run.to - kCorner; at += rhythm.wide) bays.push_back(plain(at, at + rhythm.wide));
    return bays;
}

namespace {

// Puts what lies right behind the low walls in the south after the rest (WallMass::comes_last). Says how many faces come before that.
int put_seam_last(const Walls& walls, std::vector<Corner>& corners) {
    const auto is_seam = [&](const Corner* around) {
        const double x = static_cast<double>(around[0].x + around[3].x) / 2, y = static_cast<double>(around[0].y + around[3].y) / 2;
        const int column = static_cast<int>(std::floor((x - walls.x()) / kTile));
        // It begins below the outer edge of the wall, which is cut back a little.
        for (const double more : {0.0, static_cast<double>(Walls::kCut)}) {
            if (WallMass::comes_last(walls, column, static_cast<int>(std::floor((y + more - walls.y()) / kTile)))) return true;
        }
        return false;
    };
    std::vector<Corner> seam;
    size_t kept = 0;
    for (size_t i = 0; i < corners.size(); i += 4) {
        const bool last = is_seam(&corners[i]);
        for (size_t j = i; j < i + 4; j++) {
            if (last) seam.push_back(corners[j]);
            else corners[kept++] = corners[j];
        }
    }
    corners.resize(kept);
    corners.insert(corners.end(), seam.begin(), seam.end());
    return static_cast<int>(kept / 4);
}

// To the nearest of all runs, as far as it matters: a face stands on the line of its own one, or a little before or behind that.
size_t run_of(const std::vector<Run>& runs, const Corner* around) {
    double x = 0, y = 0;
    for (int i = 0; i < 4; i++) x += static_cast<double>(around[i].x) / 4, y += static_cast<double>(around[i].y) / 4;
    const auto way_to = [&](const Run& run) {
        const bool north = run.side == WallFrame::kNorth;
        const double along = north ? x : y;
        return std::fabs((north ? y : x) - run.at) + std::max({run.from - along, along - run.to, 0.0});
    };
    return static_cast<size_t>(std::min_element(runs.begin(), runs.end(), [&](const Run& a, const Run& b) { return way_to(a) < way_to(b); }) - runs.begin());
}

// Puts the quads from one to another in the order of the runs that they belong to, and says which these are.
void part_by_run(UpperStorey& storey, int from, int to) {
    const std::vector<Corner> all(storey.corners.begin() + from * 4, storey.corners.begin() + to * 4);
    if (storey.runs.empty()) return;
    std::vector<size_t> runs;
    for (size_t i = 0; i < all.size(); i += 4) runs.push_back(run_of(storey.runs, &all[i]));
    int at = from;
    for (size_t run = 0; run < storey.runs.size(); run++) {
        const int first = at;
        for (size_t i = 0; i < runs.size(); i++) {
            if (runs[i] == run) std::copy_n(all.begin() + static_cast<std::ptrdiff_t>(i) * 4, 4, storey.corners.begin() + at++ * 4);
        }
        if (at > first) storey.parts.push_back({first, at, run});
    }
}

// Beside solid stone a wall goes down below the crown of the others (StoreyMason::foot). Where another wall goes on south of that stone one looks over it into a recess, and
// it hides the lower part of that. So of the quads from this one on, such a foot comes to the front, to what lies around the room. Says how many these are.
int sink(UpperStorey& storey, int from) {
    constexpr float kLevel = 0.1f, kDeep = 4;
    const float crown = static_cast<float>(storey.crown);
    const auto begin = storey.corners.begin() + from * 4;
    const auto is_in_a_recess = [&](const Corner* around) {
        const auto [lowest, highest] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
        if (highest > crown + kLevel || lowest > crown - kDeep) return false;
        const Run& run = storey.runs[run_of(storey.runs, around)];
        return run.side != WallFrame::kNorth && static_cast<double>(std::max({around[0].y, around[1].y, around[2].y, around[3].y})) < run.to - 1;
    };
    std::vector<Corner> below, rises;
    for (auto face = begin; face != storey.corners.end(); face += 4) {
        std::vector<Corner>& to = !storey.runs.empty() && is_in_a_recess(&*face) ? below : rises;
        to.insert(to.end(), face, face + 4);
    }
    std::copy(rises.begin(), rises.end(), begin);
    storey.corners.resize(storey.corners.size() - below.size());
    storey.corners.insert(storey.corners.begin() + storey.mass * 4, below.begin(), below.end());
    const int first = storey.mass, count = static_cast<int>(below.size() / 4);
    storey.mass += count;
    part_by_run(storey, first, storey.mass);
    return count;
}

}  // namespace

// The walls at the sides go on a little behind the low one in the south.
void StoreyBuilder::lose_in_the_dark(size_t from) {
    const double south = WallMass(site_.walls).south();
    darken(storey_.corners, from, [&](const Corner& corner) { return 1 - eased((corner.y - south) / UpperStorey::kFades); });
}

// And says to which walls it belongs
void StoreyBuilder::add(Hall::Build build) {
    const int first = count();
    if (build) build(site_, storey_.corners);
    part_by_run(storey_, first, count());
}

bool StoreyBuilder::step() {
    std::vector<Corner>& corners = storey_.corners;
    const size_t from = corners.size();
    switch (stage_) {
        case kMass:
            storey_.runs = site_.runs;
            storey_.crown = site_.walls.base() + site_.walls.high();
            if (hall_.surround) hall_.surround(site_, corners);
            storey_.mass = put_seam_last(site_.walls, corners);
            if (hall_.surround) {
                std::vector<Corner> stones;
                back_walls(site_, stones);
                const int backs = static_cast<int>(stones.size() / 4);
                close_walls(site_, stones);
                corners.insert(corners.begin() + storey_.mass * 4, stones.begin(), stones.end());
                storey_.mass += backs;
            }
            rises_ = count();
            stage_ = hall_.raise ? kWalls : kOrder;
            break;
        case kWalls:
            if (!hall_.raise(site_, part_++, corners)) stage_ = kOrder;
            lose_in_the_dark(from);
            break;
        case kOrder:  // of all these parts together, because a face near a corner may belong to the wall behind the one that was built
            rises_ += sink(storey_, rises_);
            part_by_run(storey_, rises_, count());
            stage_ = kRest;
            break;
        case kRest:
            storey_.walls = count();
            if (hall_.surround) add(edge_walls);
            storey_.rear = count();
            add(hall_.before);
            lose_in_the_dark(from);
            add(hall_.frame);
            storey_.quads = count();
            if (hall_.moment.body) hall_.moment.body(site_.fine, corners);
            storey_.moving = count();
            stage_ = kDone;
            break;
        case kDone: return false;
    }
    for (size_t i = from; i + 3 < corners.size(); i += 4) std::swap(corners[i + 2], corners[i + 3]);  // around the face
    return stage_ != kDone;
}

UpperStorey build_upper_storey(const StoreySite& site, const Hall& hall) {
    StoreyBuilder builder(site, hall);
    while (builder.step()) {}
    return builder.take();
}

}  // namespace beyond
