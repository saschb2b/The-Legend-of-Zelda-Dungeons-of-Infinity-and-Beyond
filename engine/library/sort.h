// The order in which ds_list_sort and ds_grid_sort put things.
#pragma once

#include <algorithm>
#include <utility>
#include <vector>

#include "script/convert.h"

namespace beyond {

// Puts things in the order of a value that `value_of` gives of each, from the lowest or from the highest on. Things that are
// equal keep their order.
//
// Measured: GameMaker takes a number and a text for two things of which the earlier one always has to move back, or with the
// highest first never. So numbers and texts in the same list end up in an order that depends on the way of sorting. This is
// the simple one that gives the recorded result: each new thing moves forward past all those that belong behind it. Only
// things that are already in order are the usual case for long lists, everything else is merged from sorted pieces.
template <typename Thing, typename ValueOf>
void sort_by_value(std::vector<Thing>& things, bool ascending, ValueOf&& value_of) {
    // Whether `later`, which stands behind `earlier`, belongs before it.
    const auto moves_forward = [&](const Thing& earlier, const Thing& later) {
        const Value &a = value_of(earlier), &b = value_of(later);
        if ((a.text() == nullptr) != (b.text() == nullptr)) return ascending;
        const Order order = compare(a, b, 0);
        return order == (ascending ? Order::kGreater : Order::kLess);
    };
    constexpr size_t kPiece = 16;
    for (size_t start = 0; start < things.size(); start += kPiece) {
        for (size_t next = start + 1; next < std::min(start + kPiece, things.size()); next++) {
            size_t to = next;
            while (to > start && moves_forward(things[to - 1], things[next])) to--;
            std::rotate(things.begin() + static_cast<ptrdiff_t>(to), things.begin() + static_cast<ptrdiff_t>(next), things.begin() + static_cast<ptrdiff_t>(next + 1));
        }
    }
    std::vector<Thing> merged;
    for (size_t length = kPiece; length < things.size(); length *= 2) {
        merged.clear();
        merged.reserve(things.size());
        for (size_t start = 0; start < things.size(); start += 2 * length) {
            size_t left = start, right = std::min(start + length, things.size());
            const size_t left_end = right, right_end = std::min(right + length, things.size());
            while (left < left_end || right < right_end) {
                const bool takes_right = left == left_end || (right < right_end && moves_forward(things[left], things[right]));
                merged.push_back(std::move(things[takes_right ? right++ : left++]));
            }
        }
        things.swap(merged);
    }
}

}  // namespace beyond
