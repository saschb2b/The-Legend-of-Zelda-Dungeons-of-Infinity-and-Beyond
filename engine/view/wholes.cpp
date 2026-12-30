#include "view/wholes.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <utility>

namespace beyond {

namespace {
constexpr float kLongest = 88, kLeast = 7;  // of a thing that is one, and how high it has to be to hide anything
constexpr double kBlock = 2 * kTile;

struct Around {
    Rectangle place;
    float low = 0, high = 0;
    bool is_empty = true;

    void add(const Rectangle& other, float its_low, float its_high) {
        place = is_empty ? other : Rectangle{std::min(place.left, other.left), std::min(place.top, other.top), std::max(place.right, other.right), std::max(place.bottom, other.bottom)};
        low = is_empty ? its_low : std::min(low, its_low);
        high = is_empty ? its_high : std::max(high, its_high);
        is_empty = false;
    }
    bool is_long() const { return std::max(place.right - place.left, place.bottom - place.top) > kLongest; }
};

bool touch(const WholePart& one, const WholePart& other) {
    constexpr float kNear = 0.5f;
    if (one.hangs != other.hangs) return false;
    const Rectangle &a = one.place, &b = other.place;
    return a.left < b.right + kNear && b.left < a.right + kNear && a.top < b.bottom + kNear && b.top < a.bottom + kNear && one.low < other.high + kNear && other.low < one.high + kNear;
}
}  // namespace

void find_wholes(const std::vector<WholePart>& parts, Props& to) {
    std::vector<size_t> chief(parts.size());  // of the bodies that touch each other one stands for all
    std::iota(chief.begin(), chief.end(), size_t{0});
    const auto find = [&](size_t part) {
        while (chief[part] != part) part = chief[part] = chief[chief[part]];
        return part;
    };
    const auto block_of = [](float at) { return static_cast<int>(std::floor(static_cast<double>(at) / kBlock)); };
    std::map<std::pair<int, int>, std::vector<size_t>> near;
    for (size_t part = 0; part < parts.size(); part++) {
        if (!parts[part].is_body || parts[part].own >= 0) continue;
        const Rectangle& place = parts[part].place;
        for (int row = block_of(place.top); row <= block_of(place.bottom); row++) {
            for (int column = block_of(place.left); column <= block_of(place.right); column++) {
                std::vector<size_t>& here = near[{row, column}];
                for (const size_t other : here) {
                    if (find(other) != find(part) && touch(parts[part], parts[other])) chief[find(part)] = find(other);
                }
                here.push_back(part);
            }
        }
    }
    std::map<size_t, Around> bodies;
    for (size_t part = 0; part < parts.size(); part++) {
        if (parts[part].is_body && parts[part].own < 0) bodies[find(part)].add(parts[part].place, parts[part].low, parts[part].high);
    }
    // One after the other: those that somebody knows, whole bodies, those that are too long together, and blocks
    std::map<std::pair<int, std::pair<int, int>>, std::vector<size_t>> wholes;
    for (size_t part = 0; part < parts.size(); part++) {
        const WholePart& one = parts[part];
        if (one.own >= 0) {
            wholes[{-1, {one.own, 0}}].push_back(part);
            continue;
        }
        const size_t its = one.is_body ? find(part) : 0;
        const bool is_whole = one.is_body && !bodies[its].is_long(), is_large = std::max(one.place.right - one.place.left, one.place.bottom - one.place.top) > static_cast<float>(2 * kBlock);
        if (is_whole || (one.is_body && is_large)) wholes[{is_whole ? 0 : 1, {static_cast<int>(is_whole ? its : part), 0}}].push_back(part);
        else wholes[{one.stays ? 4 : one.hangs ? 3 : 2, {block_of((one.place.top + one.place.bottom) / 2), block_of((one.place.left + one.place.right) / 2)}}].push_back(part);
    }
    for (const auto& [key, its] : wholes) {
        Around all;
        for (const size_t part : its) all.add(parts[part].place, parts[part].low, parts[part].high);
        const WholePart& first = parts[its.front()];
        if (all.high - all.low < kLeast && !first.is_deck) continue;
        const bool all_barrier = std::all_of(its.begin(), its.end(), [&](size_t part) { return parts[part].is_barrier; });
        Props::Whole& whole = to.wholes.emplace_back(Props::Whole{all.place, all.low, all.high, static_cast<uint32_t>(to.quads.size()), 0, first.house, 0, first.is_deck, first.stays, all_barrier});
        for (const size_t part : its) {
            to.quads.push_back(parts[part].quads);
            if (parts[part].shades.count > 0) to.quads.push_back(parts[part].shades);
            whole.leaves = std::max(whole.leaves, parts[part].leaves);
        }
        whole.count = static_cast<uint32_t>(to.quads.size()) - whole.first;
    }
}

}  // namespace beyond
