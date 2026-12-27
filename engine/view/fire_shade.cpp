#include "view/fire_shade.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace beyond {

namespace {

constexpr float kOwn = 9;         // pixels around it that are itself, or the wall which it hangs on
constexpr float kBelow = 5;       // What it stands on, or the iron that holds it, begins so close to it,
constexpr float kOwnThing = 23;   // goes no further,
constexpr float kOver = 8;        // is no more than that higher than itself
constexpr float kOnFloor = 2;     // and more than that over the floor
constexpr float kNothing = -1e3f;  // is in the way of a ray
// Points of a flame, in pixels. The last ones only count where places are that close.
constexpr struct {
    int across, down;
    float up;
} kPoints[] = {{0, 0, 3}, {4, 0, 0}, {-4, 0, 0}, {0, 4, 0}, {0, -4, 0}, {2, 2, 1.5f}, {-2, -2, 1.5f}};

}  // namespace

float FireShade::until(double at_x, double at_y) const {
    const float across = static_cast<float>((at_x - static_cast<double>(x)) / apart) - 0.5f, down = static_cast<float>((at_y - static_cast<double>(y)) / apart) - 0.5f;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    if (column < 0 || row < 0 || column + 1 >= size || row + 1 >= size) return 0;
    const uint8_t* const here = dark.data() + static_cast<size_t>(row) * static_cast<size_t>(size) + static_cast<size_t>(column);
    const float part = across - static_cast<float>(column), under = down - static_cast<float>(row);
    const auto between = [part](uint8_t left, uint8_t right) { return static_cast<float>(left) + (static_cast<float>(right) - static_cast<float>(left)) * part; };
    const float above = between(here[0], here[1]), below = between(here[size], here[size + 1]);
    return high_of((above + (below - above) * under) / 255);
}

float ShadeOfLamps::kept(int lamp, float high) const { return std::clamp((until[lamp] * FireShade::kHighest - high) / FireShade::kSoft, 0.0f, 1.0f); }

float ShadeOfLamps::until_there(float high, float covered) {
    const float part = std::clamp((covered - 0.71f) / 0.29f, 0.0f, 1.0f);
    return (std::min(high, FireShade::kSoft) * std::min(covered * 1.4f, 1.0f) + std::max(high - FireShade::kSoft, 0.0f) * part * part * (3 - 2 * part)) / FireShade::kHighest;
}

FireRays::FireRays() : distances_(kPlaces + 2) {
    for (int step = 1; step < static_cast<int>(distances_.size()); step++) {
        Distance& line = distances_[static_cast<size_t>(step)];
        for (int i = -step; i <= step; i++) {
            const float far = std::sqrt(static_cast<float>(step * step + i * i));
            line.far.middle()[i] = far;
            line.part.middle()[i] = 1 / far;
        }
    }
}

FireShade FireRays::shine(const HeightMap& heights, float x, float y, float z, float reach, int apart, float stands, bool leans, float around) {
    come_out(x, y, [&](float there_x, float there_y) { return heights.at(static_cast<double>(there_x), static_cast<double>(there_y)) - z; });
    apart_ = apart;
    half_ = std::clamp(static_cast<int>(std::ceil(reach / static_cast<float>(apart))), 4, kPlaces);
    size_ = 2 * half_ + 1;
    const int left = static_cast<int>(std::floor(x)) - half_ * apart, top = static_cast<int>(std::floor(y)) - half_ * apart;
    read(heights, left, top);
    free_own(heights, left, top, z, stands, around);
    for (int row = 0; row < size_; row++) {
        for (int column = 0; column < size_; column++) high_[1][index(row, column)] = high_[0][index(column, row)];
    }
    // No part of a flame is over the foot of the wall that it hangs on.
    const auto wall_at = [&](float across, float down) {
        const double there_x = static_cast<double>(x + across), there_y = static_cast<double>(y + down);
        return heights.has_scenery(there_x, there_y) ? 0 : heights.at(there_x, there_y);
    };
    const float ground = std::max(wall_at(0, 0), stands) + kOnFloor;
    constexpr float kFurthest = 4;                    // of these points from the middle
    float points = 0, gone[2] = {}, leaned[2] = {};  // so many, how far these are to the right and to the front altogether, and how far if those there count more
    for (const auto& point : kPoints) {
        if (point.across % apart || point.down % apart) continue;
        const float up = std::max(z + point.up, 1.0f);
        if (points > 0 && wall_at(static_cast<float>(point.across), static_cast<float>(point.down)) > ground) continue;
        const float aside[2] = {static_cast<float>(point.across), static_cast<float>(point.down)};
        const float counts[3] = {1, leans ? aside[0] / kFurthest : 0, leans ? aside[1] / kFurthest : 0};
        for (const bool turned : {false, true}) {
            const int across = point.across / apart, down = point.down / apart, column = half_ + (turned ? down : across), row = half_ + (turned ? across : down);
            go(turned, column, row, 1, size_ - 1 - row, up, counts);
            go(turned, column, row, -1, row, up, counts);
        }
        points++;
        for (int way = 0; way < 2; way++) gone[way] += aside[way], leaned[way] += aside[way] * aside[way];
    }
    FireShade shade;
    shade.apart = apart;
    shade.size = size_;
    shade.x = static_cast<float>(left);
    shade.y = static_cast<float>(top);
    put(0, 1 / points, shade.dark);
    for (int way = 0; way < (leans ? 2 : 0); way++) {
        const float all = points + gone[way] / kFurthest;
        put(way + 1, 1 / all, shade.leaning[way]);
        shade.leans[way] = (gone[way] + leaned[way] / kFurthest) / all - gone[way] / points;
    }
    return shade;
}

// All of the flame, and what its right or its front counts more. Several rows at a time, because in what was found with rows and columns exchanged they lie side by side.
void FireRays::put(int way, float part, std::vector<uint8_t>& to) const {
    constexpr int kRows = 8;
    const int size = size_;
    to.resize(sums_[0][0].size());
    float lines[kRows][2 * kPlaces + 1];
    for (int first = 0; first < size; first += kRows) {
        const int rows = std::min(kRows, size - first);
        for (int column = 0; column < size; column++) {
            const float *const all = sums_[0][1].data() + index(first, column), *const more = sums_[way][1].data() + index(first, column);
            for (int i = 0; i < rows; i++) lines[i][column] = way > 0 ? all[i] + more[i] : all[i];
        }
        for (int i = 0; i < rows; i++) {
            const float *const all = sums_[0][0].data() + index(0, first + i), *const more = sums_[way][0].data() + index(0, first + i);
            float* const line = lines[i];
            for (int column = 0; column < size; column++) line[column] += way > 0 ? all[column] + more[column] : all[column];
            uint8_t* const codes = to.data() + index(0, first + i);
            for (int column = 0; column < size; column++) codes[column] = static_cast<uint8_t>(std::min(FireShade::coded(line[column] * part) * 255 + 0.5f, 255.0f));
        }
    }
}

void FireRays::read(const HeightMap& heights, int left, int top) {
    const size_t size = static_cast<size_t>(size_), apart = static_cast<size_t>(apart_);
    for (int i = 0; i < 2; i++) high_[i].resize(size * size);
    for (auto& sums : sums_) sums[0].assign(size * size, 0), sums[1].assign(size * size, 0);
    // A body is as high in a place as anywhere in there. A wall is thick and leans back, so where that is cut by the edge of a place it only begins with the next one, or
    // it would be in the way of light that goes along its foot.
    std::vector<int16_t>&bodies = pixels_[0], &walls = pixels_[1];
    for (std::vector<int16_t>& line : pixels_) line.resize(size * apart);
    const int from_x = left - static_cast<int>(heights.x), from_y = top - static_cast<int>(heights.y), wide = size_ * apart_;
    const int first = std::clamp(-from_x, 0, wide), last = std::clamp(heights.width - from_x, first, wide);
    for (int row = 0; row < size_; row++) {
        const int above = from_y + row * apart_, below = above + apart_;
        std::fill(bodies.begin(), bodies.end(), int16_t{0});
        std::fill(walls.begin(), walls.end(), int16_t{0});
        if (above >= 0 && below <= heights.height) std::fill(walls.begin() + first, walls.begin() + last, HeightMap::kOpen);
        for (int y = std::max(above, 0); y < std::min(below, heights.height); y++) {
            const int16_t* const from = heights.for_lamps().data() + static_cast<ptrdiff_t>(y) * heights.width + from_x;
            for (int i = first; i < last; i++) {
                const int16_t here = from[i];
                const bool is_body = (here & HeightMap::kHasFloor) != 0;
                const size_t at = static_cast<size_t>(i);
                bodies[at] = std::max(bodies[at], is_body ? here : int16_t{0});
                walls[at] = std::min(walls[at], is_body ? HeightMap::kOpen : here);
            }
        }
        for (size_t beside = 1; beside < apart; beside++) {
            for (size_t column = 0; column < size; column++) {
                bodies[column * apart] = std::max(bodies[column * apart], bodies[column * apart + beside]);
                walls[column * apart] = std::min(walls[column * apart], walls[column * apart + beside]);
            }
        }
        float* const to = high_[0].data() + index(0, row);
        for (size_t column = 0; column < size; column++) {
            const int16_t wall = walls[column * apart];
            to[column] = static_cast<float>(std::max(bodies[column * apart], wall == HeightMap::kOpen ? int16_t{0} : wall)) * (1.0f / HeightMap::kSteps);
        }
    }
}

// What belongs to the lamp keeps nothing from its surroundings: the body that it stands on, or the iron that holds it, as far as that goes on without a gap, and
// whatever is as close as the wall which it hangs on. A hearth stands behind the light that its fire throws into the room, and would have a shadow beside it on its wall.
void FireRays::free_own(const HeightMap& heights, int left, int top, float z, float stands, float around) {
    const auto far = [&](const Place& at) { return std::hypot(static_cast<float>(at.across), static_cast<float>(at.down)) * static_cast<float>(apart_); };
    const auto each_within = [&](float reach, auto&& use) {
        const int most = std::min(static_cast<int>(reach) / apart_, half_);
        for (int down = -most; down <= most; down++) {
            for (int across = -most; across <= most; across++) {
                if (const Place at{across, down}; far(at) < reach) use(at);
            }
        }
    };
    const auto high_at = [&](const Place& at) -> float& { return high_[0][index(half_ + at.across, half_ + at.down)]; };
    const auto is_body = [&](const Place& at) {
        for (int i = 0; i < apart_ * apart_; i++) {
            if (heights.has_scenery(left + (half_ + at.across) * apart_ + i % apart_, top + (half_ + at.down) * apart_ + i / apart_)) return true;
        }
        return false;
    };
    const auto take = [&](const Place& at) {
        float& high = high_at(at);
        if (high <= stands + kOnFloor || high > z + kOver || !is_body(at)) return;
        high = stands;
        own_.push_back(at);
    };
    own_.clear();
    each_within(kBelow, take);
    for (size_t i = 0; i < own_.size(); i++) {
        const Place from = own_[i];
        for (const Place& way : {Place{1, 0}, Place{-1, 0}, Place{0, 1}, Place{0, -1}}) {
            const Place to{from.across + way.across, from.down + way.down};
            if (std::max(std::abs(to.across), std::abs(to.down)) <= half_ && far(to) < kOwnThing) take(to);
        }
    }
    each_within(kOwn, [&](const Place& at) { high_at(at) = std::min(high_at(at), stands); });
    const auto place_of = [&](float pixels) { return std::max(static_cast<int>(std::floor(pixels / static_cast<float>(apart_))), -half_); };
    for (int down = place_of(-2 * around); down < 0; down++) {
        for (int across = place_of(-around); across <= std::min(place_of(around), half_); across++) {
            if (const Place at{across, down}; is_body(at)) high_at(at) = std::min(high_at(at), stands);
        }
    }
}

// From there down or up, in one line behind the other. Every place hands on how steeply light has to rise to get over all that it has met.
void FireRays::go(bool turned, int from_column, int from_row, int outwards, int lines, float up, const float (&counts)[3]) {
    const float reach = static_cast<float>(half_ + 1), apart = static_cast<float>(apart_), part_up = 1 / apart;
    Line steep[2], rises;
    std::fill(std::begin(steep[0].places), std::end(steep[0].places), kNothing);
    for (int step = 1; step <= std::min(lines, half_ + 1); step++) {
        const float whole = static_cast<float>(step), part = 1 / whole;
        const int most = std::min(step, static_cast<int>(std::sqrt(reach * reach - whole * whole)));
        const int first = -std::min(most, from_column), last = std::min(most, size_ - 1 - from_column);
        // A ray comes between two places of the line before. At a corner there is only one.
        float *const before = steep[(step + 1) % 2].middle(), *const now = steep[step % 2].middle(), *const rise = rises.middle();
        before[-step] = before[1 - step];
        before[step] = before[step - 1];
        for (int i = first; i < 0; i++) rise[i] = before[i] - (before[i + 1] - before[i]) * static_cast<float>(i) * part;
        for (int i = 0; i <= last; i++) rise[i] = before[i] + (before[i - 1] - before[i]) * static_cast<float>(i) * part;
        const Distance& distance = distances_[static_cast<size_t>(step)];
        const float *const far = distance.far.middle(), *const near = distance.part.middle();
        for (int i = first; i <= last; i++) {
            const float falls = std::max(rise[i] + FireShade::kFalls, 0.0f) * part;
            rise[i] -= up + rise[i] * (far[i] * apart) < FireShade::kEndless ? falls : 0.0f;
        }
        const size_t line = index(from_column, from_row + outwards * step);
        const float* const high = high_[turned].data() + line;
        for (int i = first; i <= last; i++) now[i] = std::max(rise[i], (high[i] - up) * (near[i] * part_up));
        // Of two that meet at a corner one is enough.
        const int corner = turned ? step - 1 : step;
        const int begins = std::max(first, -corner), ends = std::min(last, corner);
        for (int i = begins; i <= ends; i++) rise[i] = std::clamp(up + rise[i] * (far[i] * apart), 0.0f, FireShade::kHighest);
        for (int way = 0; way < 3; way++) {
            if (counts[way] == 0) continue;
            float* const sums = sums_[way][turned].data() + line;
            for (int i = begins; i <= ends; i++) sums[i] += rise[i] * counts[way];
        }
    }
}

}  // namespace beyond
