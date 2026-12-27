// What lies around the rooms (view/distant_places.h): always the same at the same place, below all rooms, small enough for a slow device, and every
// cell keeps to its own ground, or the order in which they are drawn would not do.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "system_checks.h"
#include "view/distant_places.h"

using namespace beyond;

namespace {

constexpr Distance kPlaces[] = {Distance::kCastle, Distance::kHalls, Distance::kPrison, Distance::kCrypts, Distance::kSewers, Distance::kVillage,
                                Distance::kDunes, Distance::kCrowns, Distance::kReef, Distance::kCaverns, Distance::kClouds, Distance::kFortress, Distance::kCaves, Distance::kStars};
constexpr int kCells = 24;  // to each side of the first

template <typename Look> void each_cell(Look look) {
    for (const Distance place : kPlaces) {
        for (int at = 0; at < 4 * kCells * kCells; at++) {
            const int column = at % (2 * kCells) - kCells, row = at / (2 * kCells) - kCells;
            std::vector<Corner> patches;
            add_distant(patches, place, column, row);
            look(place, column, row, patches);
        }
    }
}

int kind_of(const Corner& corner) { return static_cast<int>(corner.colour >> 24) / Patch::kStep; }

void test_places() {
    constexpr float kLittle = 0.1f, kOver = 22;
    bool low = true, whole = true, kept = true, twice = true, right = true;
    each_cell([&](Distance place, int column, int row, const std::vector<Corner>& patches) {
        whole = whole && patches.size() % 4 == 0;
        const float left = static_cast<float>(column * kDistantWide), top = static_cast<float>(row * kDistantDeep);
        for (size_t i = 0; i + 3 < patches.size(); i += 4) {
            const Corner &first = patches[i], &aside = patches[i + 1], &last = patches[i + 2];
            const int kind = kind_of(first);
            const float y = (first.y + last.y) / 2;
            const bool inside = std::min(first.x, last.x) > left - kOver && std::max(first.x, last.x) < left + kDistantWide + kOver && y > top - kOver && y < top + kDistantDeep + kOver;
            if (kind < Patch::kShaft) {
                low = low && std::max(first.z, last.z) <= kDistantTop + kLittle;
                if (!inside && kept) printf("place %d: something of cell %d, %d stands at %.0f, %.0f\n", static_cast<int>(place), column, row, first.x - left, y - top);
                kept = kept && inside;
            }
            if (kind == Patch::kBand || kind == Patch::kShaft) continue;
            const float wide = aside.x - first.x, tall = std::hypot(last.y - aside.y, last.z - aside.z);
            right = right && std::fabs(wide - (aside.u - first.u)) < kLittle && std::fabs(tall - (aside.v - last.v)) < kLittle && first.u == -aside.u && last.v == -aside.v;
        }
        std::vector<Corner> again;
        add_distant(again, place, column, row);
        twice = twice && again.size() == patches.size() && (again.empty() || std::memcmp(again.data(), patches.data(), again.size() * sizeof(Corner)) == 0);
    });
    check(whole, "all patches have four corners");
    check(low, "nothing reaches up to the rooms");
    check(kept, "everything stands in its own cell");
    check(right, "a patch says how large it is, or its edge would be cut off");
    check(twice, "and all is the same every time");
}

void test_size() {
    constexpr size_t kMost = 60, kMean = 24;  // patches of one cell
    for (const Distance place : kPlaces) {
        size_t most = 0, all = 0;
        each_cell([&](Distance one, int, int, const std::vector<Corner>& patches) {
            if (one != place) return;
            most = std::max(most, patches.size() / 4);
            all += patches.size() / 4;
        });
        const size_t mean = all / (4 * kCells * kCells);
        printf("place %d: %zu patches in a cell, %zu at most\n", static_cast<int>(place), mean, most);
        check(most <= kMost && mean <= kMean, "a cell has few patches");
    }
}

// Whoever looks for something in the picture has to know what is in it.
void test_floors() {
    bool around = true;
    for (int floor = 1; floor <= 12; floor++) around = around && distance_of(floor, false) != Distance::kNone;
    check(around, "there is something around the rooms of every floor");
    check(distance_of(0, false) == Distance::kNone && distance_of(13, false) == Distance::kNone, "but not under the open sky, and among the stars");
    check(distance_of(6, true) == Distance::kVillage && distance_of(6, false) == Distance::kCaves && distance_of(10, true) == Distance::kCaverns, "houses in the village have it around them, and those in the rock do not");
}

}  // namespace

int main() {
    test_places();
    test_size();
    test_floors();
    return result();
}
