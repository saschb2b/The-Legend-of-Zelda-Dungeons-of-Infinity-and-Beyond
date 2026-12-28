// The counters of shops and taverns (view/counters.h).
#include "view/counters.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/models.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

constexpr int kSheetLeft = 80, kSheetTop = 80, kSheetWide = 6, kSheetHigh = 3;

int sheet_tile(int column, int row) { return (kSheetTop + row) * Sheet::kColumns + kSheetLeft + column; }
bool has_colour(const Corner& corner, PaintBox::Colour colour) { return is_painted(corner) && static_cast<int>((WoodGrain::without(corner).u - Props::kOnCanvas) / PaintBox::kField) == colour; }

// Whether a face lies over that place of the floor, whichever way around it goes
bool lies_over(const Corner* face, double x, double y) {
    bool left = false, right = false;
    for (int i = 0; i < 4; i++) {
        const Corner &a = face[i], &b = face[(i + 1) % 4];
        const double side = (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
        left = left || side > 1e-6;
        right = right || side < -1e-6;
    }
    return left != right;
}

void test_tiles() {
    const Sheet sheet;
    int parts = 0;
    for (int at = 0; at < Sheet::kColumns * Sheet::kRows; at++) {
        const CounterTile tile = counter_tile(at);
        if (tile.part == CounterTile::kNothing) continue;
        parts++;
        check(sheet.prop(static_cast<uint32_t>(at), Sheet::kWall).shape == (tile.part == CounterTile::kTop ? Prop::kTop : Prop::kFront), "the sheet has a counter there, too: " + std::to_string(at));
    }
    check_same(parts, kSheetWide * kSheetHigh - 2, "tiles of counters");
}

// Each tile by itself
void test_bodies() {
    using Add = void (*)(Modeller&, const CounterTile&);
    for (int at = 0; at < kSheetWide * kSheetHigh; at++) {
        const CounterTile tile = counter_tile(sheet_tile(at % kSheetWide, at / kSheetWide));
        if (tile.part == CounterTile::kNothing) continue;
        const bool is_top = tile.part == CounterTile::kTop, ends = tile.ends || tile.corner;
        const std::string name = "tile " + std::to_string(at % kSheetWide) + ", " + std::to_string(at / kSheetWide) + " of the counter";
        size_t faces[2] = {};
        for (const bool fine : {true, false}) {
            std::vector<Corner> under, over;
            Modeller below(space_on_floor(0, 0, 0, 0, 0), fine, under), above(space_on_floor(0, 0, 0, 0, 0), fine, over);
            for (const Add add : {is_top ? add_counter_top : add_counter_back}) add(below, tile);
            for (const Add add : {is_top ? add_counter_braid : add_counter_front}) add(above, tile);
            check(!under.empty() && over.empty() == (is_top && !ends), name + " has its parts");
            under.insert(under.end(), over.begin(), over.end());
            faces[fine] = under.size() / 4;
            const Extent size = extent_of(under);
            check(std::all_of(under.begin(), under.end(), is_painted), name + " has colours of its own");
            // A post stands between two tiles, and the cloth hangs down before the edge.
            check(size.left > -1.05 && size.right < kTile + 0.5 && size.back > (is_top ? -0.3 : -3) && size.front < (is_top ? kTile + 0.5 : 0.15), name + " keeps to its place" + told(size));
            // The cloth hides where a front ends.
            check(size.low > -0.01 && size.high < kCounterHigh + 0.4 && size.high > kCounterHigh - (is_top ? 0.01 : 1.5), name + " is as high as it should be" + told(size));
        }
        check(faces[false] < 40 && faces[true] < 130 && faces[false] <= faces[true], name + " costs little: " + std::to_string(faces[true]) + ", " + std::to_string(faces[false]));
    }
}

// One around a corner, as it stands in the shops:
//   ##
//   ##
//   #####
//   #####
//   -----
constexpr int kColumn = 8, kRow = 9, kAll = 5, kArm = 2, kDeep = 4;
int put_counter(Room& room) {
    int tiles = 0;
    const auto put = [&](int column, int row, int from_column, int from_row) {
        room.put(Props::kUpper, kColumn + column, kRow + row, kSheetLeft + from_column, kSheetTop + from_row);
        tiles++;
    };
    put(0, 0, 2, 0), put(1, 0, 4, 0);
    put(0, 1, 1, 1), put(1, 1, 0, 1);
    put(0, 2, 1, 1), put(1, 2, 0, 2), put(2, 2, 3, 0), put(3, 2, 3, 0), put(4, 2, 4, 0);
    put(0, 3, 2, 1), put(1, 3, 3, 1), put(2, 3, 3, 1), put(3, 3, 3, 1), put(4, 3, 4, 1);
    put(0, 4, 2, 2), put(1, 4, 3, 2), put(2, 4, 3, 2), put(3, 4, 3, 2), put(4, 4, 4, 2);
    return tiles;
}

// For an eye that goes around the player all of it gets out of the way together. Neither its braid stays in the air nor the dark behind its front, and also not the middle of a
// deep one, which is nothing but cloth.
void test_as_one() {
    Room corner(true), deep(true);
    put_counter(corner);
    constexpr int kTiles[4][3][2] = {{{2, 0}, {3, 0}, {4, 0}}, {{1, 1}, {5, 0}, {0, 1}}, {{2, 1}, {3, 1}, {4, 1}}, {{2, 2}, {3, 2}, {4, 2}}};
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 3; column++) deep.put(Props::kUpper, kColumn + column, kRow + row, kSheetLeft + kTiles[row][column][0], kSheetTop + kTiles[row][column][1]);
    }
    AllAround::set(true);
    for (const Room* const room : {&corner, &deep}) {
        for (const bool fine : {true, false}) {
            const Props props = room->build(fine);
            const size_t all = bodies(props, Props::kOnUpper).size() / 4;
            size_t gone = 0;
            for (const Props::Whole& whole : props.wholes) {
                size_t faces = 0;
                for (uint32_t i = whole.first; i < whole.first + whole.count; i++) faces += props.quads[i].kind == Props::kBodies ? props.quads[i].count : 0;
                gone = std::max(gone, faces);
            }
            check(all > 0 && gone == all, "all of a counter goes together: " + std::to_string(gone) + " of its " + std::to_string(all) + " faces");
        }
    }
    AllAround::set(false);
}

void test_counter() {
    const auto is_part = [](int column, int row) { return column >= 0 && row >= 0 && row < kDeep && column < (row < kDeep - 2 ? kArm : kAll); };
    Room room(true);
    const int tiles = put_counter(room);
    // It is drawn one row higher up than it stands.
    const double left = kLeft + kColumn * kTile, top = kTop + (kRow + 1) * kTile;
    size_t faces[2] = {};
    for (const bool fine : {true, false}) {
        const Props props = room.build(fine);
        const std::vector<Corner> all = bodies(props, Props::kOnUpper);
        faces[fine] = all.size() / 4;
        const Extent size = extent_of(all);
        check(!all.empty() && std::all_of(all.begin(), all.end(), is_painted), "a counter has colours of its own");
        check(size.left > left - 0.5 && size.right < left + kAll * kTile + 0.5 && size.back > top - 0.5 && size.front < top + kDeep * kTile + 0.5, "it keeps to its tiles" + told(size));
        check(size.low > -0.01 && size.high < kCounterHigh + 0.4, "and stands on the floor" + told(size));
        check_same(static_cast<int>(std::count_if(props.cells.begin(), props.cells.end(), [](const PropCell& cell) { return cell.whole; })), tiles, "tiles that are part of it");

        // Nobody looks through it, neither where two tiles meet nor around its corners.
        int open = 0, beside = 0;
        const auto covered = [&](double x, double y) {
            for (size_t i = 0; i < all.size(); i += 4) {
                if (all[i].z > kCounterHigh - 1.1 && all[i + 2].z > kCounterHigh - 1.1 && lies_over(&all[i], left + x, top + y)) return true;
            }
            return false;
        };
        constexpr double kStep = 0.53, kEdge = 0.6;  // its corners are round
        for (double y = -1; y < kDeep * kTile + 1; y += kStep) {
            for (double x = -1; x < kAll * kTile + 1; x += kStep) {
                const auto is_there = [&](double aside, double down) { return is_part(static_cast<int>(std::floor((x + aside) / kTile)), static_cast<int>(std::floor((y + down) / kTile))); };
                const int around = is_there(-kEdge, -kEdge) + is_there(kEdge, -kEdge) + is_there(-kEdge, kEdge) + is_there(kEdge, kEdge);
                if (around == 4) open += !covered(x, y);
                if (around == 0) beside += covered(x, y);
            }
        }
        check(open == 0 && beside == 0, "its cloth is closed and ends where the drawing has it: " + std::to_string(open) + " places are open, and " + std::to_string(beside) + " beside it covered");

        // Its other end has a leaf (counter_leaf.h): a dark seam from its top to its foot, and two hinges of brass across that.
        constexpr double kSeam = (kAll - 2) * kTile + 1.4;
        std::vector<Corner> dark, brass;
        for (const Corner& corner : all) {
            if (has_colour(corner, PaintBox::kWine)) dark.push_back(corner);
            if (has_colour(corner, PaintBox::kDullGold)) brass.push_back(corner);
        }
        const Extent seam = extent_of(dark), hinges = extent_of(brass);
        const bool are_two = std::none_of(brass.begin(), brass.end(), [&](const Corner& corner) { return std::fabs(static_cast<double>(corner.y) - top - 2 * kTile - 7.5) < 1.5; });
        check(std::fabs((seam.left + seam.right) / 2 - left - kSeam) < 0.1 && seam.right - seam.left < 1, "the seam of its leaf stands where one can go behind it" + told(seam));
        check(seam.low < 1.5 && seam.high > kCounterHigh - 0.5 && seam.back < top + 2 * kTile + 1 && seam.front > top + kDeep * kTile, "it goes over all of its top and down to the lower rail" + told(seam));
        check(hinges.left < left + kSeam - 1.2 && hinges.right > left + kSeam + 1.2 && hinges.back > top + 2 * kTile + 2 && hinges.front < top + kDeep * kTile - 2 && are_two && hinges.high > kCounterHigh + 0.1,
              "and two hinges lie across it, between both braids" + told(hinges));

        // The braid stands out over the cloth, so it comes after that of all tiles beside it.
        const double foot = (kRow + 1 + kDeep) * kTile;
        const std::vector<Corner> last = bodies(props, Props::kOnUpper, foot - 1, foot + 1);
        size_t cloth = 0, braid = last.size();
        for (size_t i = 0; i < last.size(); i++) {
            if (last[i].z < kCounterHigh - 1.1 || std::fabs(static_cast<double>(last[i].x) - left - kSeam) < 1.1) continue;
            if (has_colour(last[i], PaintBox::kRust)) cloth = i;
            if (has_colour(last[i], PaintBox::kRose)) braid = std::min(braid, i);
        }
        check(cloth > 0 && braid < last.size() && cloth < braid, "its braid is seen over all of the cloth: " + std::to_string(cloth) + ", " + std::to_string(braid));

        // What the shop sells still lies on it.
        Spot spot;
        check(props.find_spot(left + 20, kTop + (kRow + 3) * kTile + 2, false, spot) && is_near(spot.z, kCounterHigh) && !spot.wall, "things lie on it: " + std::to_string(spot.z));
        check(props.find_spot(left + 20, kTop + (kRow + 4) * kTile + 2, false, spot) && is_near(spot.z, 0) && spot.wall, "and its front stands on the floor: " + std::to_string(spot.z));
    }
    check(faces[true] > faces[false], "it has fewer faces for the lighter qualities");
}

}  // namespace

int main() {
    test_tiles();
    test_bodies();
    test_counter();
    test_as_one();
    return result();
}
