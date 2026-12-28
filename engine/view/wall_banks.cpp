// Where rock slopes down to the lower floor of a room (Walls::slope_down). The game draws rough rock around such a floor as one bank, as wide as the ledge.
#include <algorithm>
#include <cstdlib>
#include <vector>

#include "view/walls.h"

namespace beyond {

namespace {

// A straight foot of the wall around that floor: its first tile, the way along it, the way to the floor, and the number of that
struct Foot {
    int column, row, length;
    int along, down_along, across, down;
    int floor;
};

}  // namespace

// Where a door leads through, the wall stands upright. So it does all along a foot behind which there is no ledge of that width, and around a pit in the floor that has only a
// narrow ring of rock around it.
void Walls::slope_down() {
    const auto is_rock = [&](int column, int row) { return kind(column, row) == kHigh && tile(column, row).ledge; };
    const auto is_floor = [&](int column, int row) { return lies(column, row) && !tile(column, row).steps && !tile(column, row).shaft; };
    const auto is_at_door = [&](int column, int row) {
        for (int i = 0; i < 9; i++) {
            if (tile(column + i % 3 - 1, row + i / 3 - 1).door) return true;
        }
        return false;
    };
    // All of them, and which floor each has before it
    std::vector<Foot> feet;
    std::vector<int> floors(tiles_.size(), -1);
    std::vector<size_t> found;
    int count = 0;
    const auto reach = [&](int column, int row) {
        if (kind(column, row) != kOpen || floors[index(column, row)] >= 0) return;
        floors[index(column, row)] = count;
        found.push_back(index(column, row));
    };
    for (int i = 0; i < width_ * height_; i++) {
        found.clear();
        reach(i % width_, i / width_);
        for (size_t at = 0; at < found.size(); at++) {
            const int column = static_cast<int>(found[at]) % width_, row = static_cast<int>(found[at]) / width_;
            reach(column - 1, row), reach(column + 1, row), reach(column, row - 1), reach(column, row + 1);
        }
        count += !found.empty();
    }
    const auto find_feet = [&](int across, int down) {
        const int lines = down ? height_ : width_, length = down ? width_ : height_;
        for (int line = 0; line < lines; line++) {
            Foot foot{0, 0, 0, down, across != 0, across, down, -1};
            for (int at = 0; at <= length; at++) {
                const int column = down ? at : line, row = down ? line : at;
                if (at < length && is_rock(column, row) && is_floor(column + across, row + down)) {
                    if (foot.length++ == 0) foot.column = column, foot.row = row;
                    foot.floor = std::max(foot.floor, floors[index(column + across, row + down)]);
                } else if (foot.length > 0) {
                    // What is shorter is the end of a wall or a step in it.
                    if (foot.length >= kDeep && foot.floor >= 0) feet.push_back(foot);
                    foot.length = 0, foot.floor = -1;
                }
            }
        }
    };
    find_feet(0, 1);
    find_feet(1, 0);
    find_feet(-1, 0);
    // Whether all of the ledge is there on one of its tiles, and nothing but rock or another floor behind it
    const auto has_ledge = [&](const Foot& foot, int at) {
        const int column = foot.column + foot.along * at, row = foot.row + foot.down_along * at;
        for (int back = 0; back < kDeep; back++) {
            if (!is_rock(column - foot.across * back, row - foot.down * back)) return false;
        }
        return !lies(column - foot.across * kDeep, row - foot.down * kDeep);
    };
    const auto is_whole = [&](const Foot& foot) {
        for (int at = 0; at < foot.length; at++) {
            if (!is_at_door(foot.column + foot.along * at, foot.row + foot.down_along * at) && !has_ledge(foot, at)) return false;
        }
        return true;
    };
    std::vector<int> all(static_cast<size_t>(count)), narrow(static_cast<size_t>(count));
    for (const Foot& foot : feet) {
        all[static_cast<size_t>(foot.floor)] += foot.length;
        if (!is_whole(foot)) narrow[static_cast<size_t>(foot.floor)] += foot.length;
    }
    std::vector<uint8_t> ahead(tiles_.size()), aside(tiles_.size());
    for (const Foot& foot : feet) {
        if (!is_whole(foot) || narrow[static_cast<size_t>(foot.floor)] * 2 > all[static_cast<size_t>(foot.floor)]) continue;
        for (int at = 0; at < foot.length * kDeep; at++) {
            const int back = at % kDeep, column = foot.column + foot.along * (at / kDeep) - foot.across * back, row = foot.row + foot.down_along * (at / kDeep) - foot.down * back;
            if (!is_at_door(column, row)) (foot.down ? ahead : aside)[index(column, row)] = static_cast<uint8_t>(back + 1);
        }
    }
    for (int row = 0; row < height_; row++) {
        for (int column = 0; column < width_; column++) {
            if (!is_rock(column, row)) continue;
            const int before = ahead[index(column, row)], beside = aside[index(column, row)];
            int depth = before && beside ? std::min(before, beside) : std::max(before, beside);
            // In a corner of the floor two of them meet.
            for (int i = 0; i < 2 * kDeep * kDeep && !depth && !is_at_door(column, row); i++) {
                const int across = (i % kDeep + 1) * (i / (kDeep * kDeep) ? 1 : -1), down = i / kDeep % kDeep + 1;
                if (!has(column + across, row) || !has(column, row + down)) continue;
                if (ahead[index(column + across, row)] == down && aside[index(column, row + down)] == std::abs(across)) depth = std::max(std::abs(across), down);
            }
            tile_of(column, row).depth = static_cast<uint8_t>(depth);
        }
    }
}

}  // namespace beyond
