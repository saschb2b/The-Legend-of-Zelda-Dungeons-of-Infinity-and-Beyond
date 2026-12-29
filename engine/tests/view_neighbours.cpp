// What stands side by side in a house is drawn from the walls to the middle, because the eye is there (view/neighbours.h): the end of a cupboard hides a part of
// the stove beside it, and not the other way round.
#include <algorithm>
#include <string>
#include <vector>

#include "system_checks.h"
#include "tests/model_pack.h"
#include "view/neighbours.h"
#include "view/prop_builder.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

constexpr double kEye = 128;

// Whether the first of two comes before the other one
bool is_first(const Neighbour& one, const Neighbour& other) { return one.row < other.row || (one.row == other.row && one.before > other.before); }

// The same room as it is and turned around: what holds on one side of the eye holds on the other.
std::vector<Neighbour> ordered(std::vector<Neighbour> all, bool turned) {
    if (turned) {
        for (Neighbour& one : all) one = {2 * kEye - one.right, 2 * kEye - one.left, one.back, one.front, one.row, one.before};
    }
    order_neighbours(all, kEye);
    return all;
}

void test_the_rule() {
    for (const bool turned : {false, true}) {
        const std::string side = turned ? ", on the other side of the room" : "";
        // A cupboard whose picture is higher begins further north on the map, so the map names it first.
        const auto pair = ordered({{72, 120, 144, 162, 20}, {40, 72, 137, 159, 20}}, turned);
        check(is_first(pair[1], pair[0]) && pair[0].row == 20 && pair[1].row == 20, "the stove at the wall comes before the cupboard beside it" + side);
        const auto row = ordered({{88, 112, 40, 56, 7}, {48, 72, 40, 56, 7}, {72, 88, 40, 56, 7}}, turned);
        check(is_first(row[1], row[2]) && is_first(row[2], row[0]), "and of three each comes before the next one" + side);
        const auto bed = ordered({{72, 88, 120, 136, 17}, {40, 72, 128, 176, 22}}, turned);
        check(is_first(bed[1], bed[0]) && bed[1].row == 17 && bed[0].row == 17, "a bed that ends further south comes in the row of the shelf beside it" + side);
        const auto behind = ordered({{72, 104, 40, 56, 7}, {64, 80, 60, 72, 9}}, turned);
        check(behind[0].row == 7 && behind[1].row == 9 && !behind[0].before && !behind[1].before, "what stands before something else stays after it" + side);
        const auto apart = ordered({{88, 112, 40, 56, 7}, {48, 72, 40, 56, 7}}, turned);
        check(!apart[0].before && !apart[1].before, "and what stands alone keeps its place" + side);
    }
    const auto both = ordered({{104, 128, 40, 56, 7}, {128, 152, 40, 56, 8}, {120, 136, 60, 72, 9}}, false);
    check(both[0].row == 7 && both[1].row == 8 && both[2].row == 9 && !both[0].before && !both[1].before && !both[2].before, "below the eye nobody sees the end of either");
}

// The range with its pan at the western wall and the shelf with the porcelain beside it, as they stand in one of the houses: both end in the same row.
void test_a_kitchen() {
    constexpr int kStove = 5, kShelf = 9, kFoot = 20;
    constexpr double kBorder = kLeft + kShelf * kTile;
    Room room(true);
    room.put_all(Props::kUpper, kStove, kFoot - 4, 4, 4, 76, 76);
    room.put_all(Props::kUpper, kShelf, kFoot - 5, 6, 5, 62, 80);
    for (const bool fine : {false, true}) {
        for (const bool from_east : {false, true}) {
            Props props = room.look();
            PropBuilder builder(props, fine);
            builder.look_from(from_east ? kLeft + kEye : kLeft);
            while (builder.step()) {}
            builder.finish();
            const std::vector<Corner> all = bodies(props, Props::kOnUpper);
            // The last corner of the stove, and the first one of the shelf
            size_t stove = 0, shelf = all.size();
            for (size_t i = 0; i < all.size(); i += 4) {
                const double middle = static_cast<double>(all[i].x + all[i + 1].x + all[i + 2].x + all[i + 3].x) / 4;
                if (middle < kBorder) stove = i;
                else shelf = std::min(shelf, i);
            }
            check(shelf < all.size() && stove > 0, "both are there");
            check((stove < shelf) == from_east, std::string("whoever looks from the ") + (from_east ? "middle of the room sees the end of the shelf, whole" : "wall sees the stove, whole") + (fine ? "" : ", also with fewer faces"));
        }
    }
}

}  // namespace

int main() {
    open_models();
    test_the_rule();
    test_a_kitchen();
    return result();
}
