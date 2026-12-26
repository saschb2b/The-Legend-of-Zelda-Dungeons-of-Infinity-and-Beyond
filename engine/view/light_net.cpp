#include "view/light_net.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace beyond {

namespace {

// On every way one looks at a cell here and there: this far away, and each stands for what lies between two of these. They are never further apart than a wall is
// thick, or one would look through it.
struct Looks {
    int count;
    float far[12], between[13];
};
constexpr Looks kFine = {12, {8, 16, 24, 32, 44, 58, 74, 90, 106, 122, 138, 154}, {4, 12, 20, 28, 38, 51, 66, 82, 98, 114, 130, 146, 162}};
constexpr Looks kCoarse = {9, {16, 32, 48, 64, 80, 96, 112, 128, 144}, {8, 24, 40, 56, 72, 88, 104, 120, 136, 152}};
const Looks& looks_of(int tiles) { return tiles > 1 ? kCoarse : kFine; }
constexpr float kQuarter = 1.5707963f;
// One that stands beside a floor looks down on the cell that it stands in from here on.
float foot_of(int tiles) { return -LightNet::kOver / looks_of(tiles).between[0]; }
constexpr float kStep = 8;  // what is as high as that over its floor hides who is behind it

// Of the light that comes from all sides, how much comes to what is level from below an angle, and to what is upright from all below it: both for the tangent
// of that angle, the second from minus a half to a half. For a wide strip of the sky each is the whole of its integral over the solid angle and the cosine.
float above_level(float steep) { return steep * steep / (1 + steep * steep); }
float angle_of(float steep) {
    const float size = std::fabs(steep), small = std::min(size, 1 / std::max(size, 0.0001f)), angle = small * (0.9724f - 0.1919f * small * small);
    return std::copysign(size > 1 ? kQuarter - angle : angle, steep);
}
float beside(float steep) { return (angle_of(steep) + steep / (1 + steep * steep)) / (2 * kQuarter); }

uint8_t byte_of(float part) { return static_cast<uint8_t>(std::min(part * 255 + 0.5f, 255.0f)); }

}  // namespace

LightNet::LightNet(int across, int down, float x, float y) : x_(x), y_(y) {
    constexpr int kLarge = 32 * 32;
    static_assert(std::size(kFine.far) == kMostSteps);
    tiles_ = across * down > kLarge ? 2 : 1;
    wide_ = static_cast<float>(tiles_ * kTile);
    columns_ = (across + tiles_ - 1) / tiles_;
    rows_ = (down + tiles_ - 1) / tiles_;
    cells.resize(static_cast<size_t>(columns_) * static_cast<size_t>(rows_));
    links_.resize(static_cast<size_t>(rows_));
    firsts_.resize(size());
    counts_.resize(size() * kWays);
    const Looks& looks = looks_of(tiles_);
    for (int i = 0; i < kWays; i++) {
        Way& way = ways_[i];
        const float turn = (static_cast<float>(i) + 0.5f) * 4 * kQuarter / kWays;
        way.across = std::cos(turn);
        way.down = std::sin(turn);
        const bool is_across = std::fabs(way.across) > std::fabs(way.down);
        way.back = static_cast<uint8_t>(is_across ? (way.across > 0 ? kWestern : kEastern) : way.down > 0 ? kNorthern : kSouthern);
        for (int step = 0; step < looks.count; step++) {
            way.columns[step] = static_cast<int8_t>(std::lround(way.across * looks.far[step] / wide_));
            way.rows[step] = static_cast<int8_t>(std::lround(way.down * looks.far[step] / wide_));
        }
    }
}

// How high what stands in a cell is, if it takes a third of it, or else its floor. The heights of the lower floor have the upper one as something that stands there.
void LightNet::measure(const RoomHeights& heights, const CellGrid& grid, bool tall, int row) {
    constexpr int kPoints = 4;  // on each side of a cell
    const HeightMap &lower = heights.lower, &upper = heights.upper;
    const float left = x_, top = y_ + static_cast<float>(row) * wide_, apart = wide_ / kPoints;
    for (int column = 0; column < columns_; column++) {
        int walls = 0, uppers = 0, banks = 0;  // of its tiles
        for (int i = 0; i < tiles_ * tiles_; i++) {
            const int across = column * tiles_ + i % tiles_ + kRim, down = row * tiles_ + i / tiles_ + kRim;
            const uint16_t there = grid.has(across, down) ? grid.cell(across, down) : kCellWall;
            walls += (there & (kCellRoof | kCellWall)) != 0;
            uppers += (there & (kCellCover | kCellWall)) != 0;
            banks += (there & (kCellUnder | kCellCover)) == kCellUnder;
        }
        const auto is_most = [&](int part) { return part * 2 >= tiles_ * tiles_; };
        const bool is_upper = lower.rises.empty() || (!tall && is_most(uppers));
        const float floor = is_upper ? 0 : kLowerFloor;
        float sums[2] = {};
        int many[2] = {};
        for (int i = 0; i < kPoints * kPoints; i++) {
            const float at_x = left + (static_cast<float>(column * kPoints + i % kPoints) + 0.5f) * apart, at_y = top + (static_cast<float>(i / kPoints) + 0.5f) * apart;
            const float over = upper.at(at_x, at_y);
            const float high = std::min(lower.rises.empty() ? over : std::max(lower.at(at_x, at_y) + kLowerFloor, over > 0 ? over : kLowerFloor), kHighest);
            sums[high >= floor + kStep] += high;
            many[high >= floor + kStep]++;
        }
        const bool stands = many[1] * 3 >= kPoints * kPoints;
        Cell& cell = cells[at(column, row)];
        cell.high = sums[stands] / static_cast<float>(many[stands]);
        // The foot of a wall is none of its floor, nor is what lies outside of it.
        cell.is_wall = is_most(walls);
        cell.is_low = !stands && !cell.is_wall && !is_most(banks);
    }
}

LightNet::Part LightNet::around(float x, float y, float reach) const {
    constexpr float kBeyond = 80;  // where it comes back further away there is hardly any left
    const auto cell = [&](float place, float begin, int most) { return std::clamp(static_cast<int>(std::floor((place - begin) / wide_)), 0, most); };
    const float far = reach + kBeyond;
    return {cell(x - far, x_, columns_), cell(y - far, y_, rows_), cell(x + far + wide_, x_, columns_), cell(y + far + wide_, y_, rows_)};
}

// The way that light takes backwards: what is higher than the cell before it shows a side, and what is lower than the one who looks shows its top, as far as
// nothing before it hides them.
void LightNet::link(int row) {
    constexpr size_t kUsual = 100;  // for a cell
    const Looks& looks = looks_of(tiles_);
    const float at_foot = foot_of(tiles_);
    std::vector<Link>& links = links_[static_cast<size_t>(row)];
    links.clear();
    links.reserve(static_cast<size_t>(columns_) * kUsual);
    uint8_t* count = &counts_[at(0, row) * kWays];
    for (int column = 0; column < columns_; column++) {
        const Cell& here = cells[at(column, row)];
        firsts_[at(column, row)] = static_cast<uint32_t>(links.size());
        for (const Way& way : ways_) {
            const size_t first = links.size();
            const float level = here.high, side = here.high + kOver;
            float over_level = 0, over_side = at_foot, before = here.high;  // so steep one looks over all that came before
            for (int step = 0; here.is_low && step < looks.count; step++) {
                const int there_x = column + way.columns[step], there_y = row + way.rows[step];
                if (!has(there_x, there_y)) break;
                const size_t place = at(there_x, there_y);
                const float high = cells[place].high, close = 1 / looks.between[step];
                const auto add = [&](size_t part, float aside, float above) {
                    const Link link{static_cast<uint16_t>(place * kSides + part), byte_of(aside), byte_of(above)};
                    if (link.aside || link.above) links.push_back(link);
                };
                if (high > before + kLeast) {
                    const float foot = std::max((before - side) * close, over_side), head = std::max((high - side) * close, foot);
                    const float low = std::max((before - level) * close, over_level), top = std::max((high - level) * close, low);
                    add(way.back, beside(head) - beside(foot), above_level(top) - above_level(low));
                    over_side = std::max(over_side, head);
                    over_level = std::max(over_level, top);
                }
                if (high < side) {
                    const float from = std::max((high - side) * close, over_side), to = std::max((high - side) / looks.between[step + 1], from);
                    add(kTop, beside(to) - beside(from), 0);
                    over_side = std::max(over_side, to);
                }
                before = high;
                if (high >= kHighest - kLeast) break;
            }
            *count++ = static_cast<uint8_t>(links.size() - first);
        }
    }
    std::vector<Link>(links).swap(links);  // no larger than it has to be
}

// Those that stand beside a low cell, then those beside them and so on.
void LightNet::find_edges() {
    const int rounds = 4 / tiles_;
    edges_.clear();
    std::vector<uint8_t> known(size());
    for (size_t i = 0; i < size(); i++) known[i] = cells[i].is_low;
    for (int round = 0; round < rounds; round++) {
        const size_t first = edges_.size();
        for (int place = 0; place < columns_ * rows_; place++) {
            if (known[static_cast<size_t>(place)]) continue;
            Edge edge{static_cast<uint16_t>(place), 0, {}};
            for (int i = 0; i < 9; i++) {
                const int column = place % columns_ + i % 3 - 1, row = place / columns_ + i / 3 - 1;
                if (has(column, row) && known[at(column, row)]) edge.from[edge.many++] = static_cast<uint16_t>(at(column, row));
            }
            if (edge.many) edges_.push_back(edge);
        }
        for (size_t i = first; i < edges_.size(); i++) known[edges_[i].cell] = 1;
    }
}

// The game shows a wall as if it lay on the floor, so its colour is the mean of some cells from its foot on.
Colour LightNet::wall_at(int column, int row, int side, float foot) const {
    const int deep = 4 - tiles_;
    Colour all;
    int many = 0;
    for (; many < deep && has(column, row) && cells[at(column, row)].high >= foot + kLeast; many++, column -= kAcross[side], row -= kDown[side]) all = all + cells[at(column, row)].paint;
    return all * (1 / static_cast<float>(std::max(many, 1)));
}

bool LightNet::sees(const Place& from, const Place& to, bool through_walls) const {
    constexpr float kOnIt = 3;  // what is hardly higher does not count, nor what one stands in
    const float across = to.x - from.x, down = to.y - from.y, up = to.z - from.z;
    const int steps = static_cast<int>(std::hypot(across, down) / wide_) + 1;  // shorter than a wall is thick
    for (int i = 1; i < steps; i++) {
        const float part = static_cast<float>(i) / static_cast<float>(steps);
        const int column = static_cast<int>(std::floor((from.x + across * part - x_) / wide_)), row = static_cast<int>(std::floor((from.y + down * part - y_) / wide_));
        if (!has(column, row)) continue;
        const Cell& cell = cells[at(column, row)];
        if (cell.high > from.z + up * part + kOnIt && !(through_walls && cell.is_wall)) return false;
    }
    return true;
}

// A side has what the place before it has for whoever looks the same way, and nobody knows that of the north.
void LightNet::shine_again(std::vector<Colour>& patches, const Part& part, const std::vector<float>& values) const {
    const auto of = [&](int column, int row, int face) {
        const float* const value = &values[at(column, row) * kValues + static_cast<size_t>(face) * 3];
        return Colour{value[0], value[1], value[2]};
    };
    shine(patches, part, [&](const Place& place) {
        const int column = std::clamp(static_cast<int>((place.x - x_) / wide_), 0, columns_ - 1), row = std::clamp(static_cast<int>((place.y - y_) / wide_), 0, rows_ - 1);
        switch (place.side) {
            case kEastern: return of(column, row, kEast);
            case kSouthern: return of(column, row, kSouth);
            case kWestern: return of(column, row, kWest);
            case kNorthern: return (of(column, row, kEast) + of(column, row, kWest)) * 0.5f;
            default: return cells[at(column, row)].is_low ? of(column, row, kLevel) : Colour{};
        }
    });
}

void LightNet::gather(const std::vector<Colour>& patches, const Part& part, std::vector<float>& to) const {
    for (int row = part.top; row < part.bottom; row++) {
        for (int column = part.left; column < part.right; column++) {
            if (cells[at(column, row)].is_low) gather(patches, column, row, &to[at(column, row) * kValues]);
        }
    }
}

void LightNet::gather(const std::vector<Colour>& patches, int column, int row, float* values) const {
    constexpr float kAside = 2.0f / kWays / 255 * kQuarter, kAbove = 1.0f / kWays / 255;
    const float below = beside(foot_of(tiles_)) + 0.5f;  // the floor on which it stands itself
    const size_t place = at(column, row);
    float faces[kFaces][3] = {};
    const Link* link = links_[static_cast<size_t>(row)].data() + firsts_[place];
    const uint8_t* count = counts_.data() + place * kWays;
    for (const Way& way : ways_) {
        float aside[3] = {};
        for (const Link* const end = link + *count++; link != end; link++) {
            const Colour& light = patches[link->patch];
            const float weight = link->aside, above = link->above;
            aside[0] += light.red * weight;
            aside[1] += light.green * weight;
            aside[2] += light.blue * weight;
            faces[kLevel][0] += light.red * above;
            faces[kLevel][1] += light.green * above;
            faces[kLevel][2] += light.blue * above;
        }
        const float to_side = std::fabs(way.across) * kAside, to_south = std::max(way.down, 0.0f) * kAside;
        float(&side)[3] = faces[way.across > 0 ? kEast : kWest];
        for (int i = 0; i < 3; i++) {
            side[i] += aside[i] * to_side;
            faces[kSouth][i] += aside[i] * to_south;
        }
    }
    const Colour& own = patches[place * kSides];
    const float floor[3] = {own.red * below, own.green * below, own.blue * below};
    for (int i = 0; i < 3; i++) {
        values[i] += faces[kLevel][i] * kAbove;
        for (int face = kEast; face < kFaces; face++) values[face * 3 + i] += faces[face][i] + floor[i];
    }
}

void LightNet::spread(std::vector<float>& to) const {
    for (const Edge& edge : edges_) {
        float sum[kValues] = {};
        for (int i = 0; i < edge.many; i++) {
            const float* const from = &to[size_t{edge.from[i]} * kValues];
            for (int value = 0; value < kValues; value++) sum[value] += from[value];
        }
        float* const values = &to[size_t{edge.cell} * kValues];
        for (int value = 0; value < kValues; value++) values[value] = sum[value] / static_cast<float>(edge.many);
    }
}

Colour LightNet::mean(const std::vector<float>& of) const {
    constexpr float kBlack = 0.05f;
    Colour sum;
    int many = 0;
    for (size_t i = 0; i < size(); i++) {
        const Cell& cell = cells[i];
        if (!cell.is_low || std::max({cell.paint.red, cell.paint.green, cell.paint.blue}) < kBlack) continue;
        const float* const level = &of[i * kValues];
        sum = sum + Colour{level[0], level[1], level[2]};
        many++;
    }
    return sum * (1 / static_cast<float>(std::max(many, 1)));
}

size_t LightNet::bytes() const {
    size_t links = 0;
    for (const std::vector<Link>& row : links_) links += row.capacity();
    return cells.size() * sizeof(Cell) + links * sizeof(Link) + firsts_.size() * sizeof(uint32_t) + counts_.size() + edges_.size() * sizeof(Edge);
}

}  // namespace beyond
