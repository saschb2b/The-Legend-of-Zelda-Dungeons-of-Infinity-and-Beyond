// What lies around the rooms (view/distant_places.h): always the same at the same place, below all rooms, small enough for a slow device, and every
// cell keeps to its own ground, or the order in which they are drawn would not do.
#include <algorithm>
#include <cstdio>
#include <cstring>

#include "system_checks.h"
#include "view/distant_places.h"

using namespace beyond;

namespace {

constexpr Distance kPlaces[] = {Distance::kCastle, Distance::kHalls, Distance::kPrison, Distance::kCrypts, Distance::kSewers, Distance::kVillage,
                                Distance::kDunes, Distance::kCrowns, Distance::kReef, Distance::kCaverns, Distance::kClouds, Distance::kFortress, Distance::kCaves};
constexpr int kCells = 24;  // to each side of the first

template <typename Look> void each_cell(Look look) {
    for (const Distance place : kPlaces) {
        for (int at = 0; at < 4 * kCells * kCells; at++) {
            const int column = at % (2 * kCells) - kCells, row = at / (2 * kCells) - kCells;
            DistantMesh mesh;
            add_distant(mesh, place, column, row, true);
            look(place, column, row, mesh);
        }
    }
}

bool same(const std::vector<Corner>& one, const std::vector<Corner>& other) {
    return one.size() == other.size() && (one.empty() || std::memcmp(one.data(), other.data(), one.size() * sizeof(Corner)) == 0);
}

void test_places() {
    constexpr float kLittle = 0.1f, kOver = 22;
    bool low = true, whole = true, kept = true, twice = true;
    each_cell([&](Distance place, int column, int row, const DistantMesh& mesh) {
        whole = whole && mesh.solid.size() % 4 == 0 && mesh.glow.size() % 4 == 0;
        const float left = static_cast<float>(column * kDistantWide), top = static_cast<float>(row * kDistantDeep);
        for (const Corner& corner : mesh.solid) {
            low = low && corner.z <= kDistantTop + kLittle;
            const bool inside = corner.x > left - kOver && corner.x < left + kDistantWide + kOver && corner.y > top - kOver && corner.y < top + kDistantDeep + kOver;
            if (!inside && kept) printf("place %d: something of cell %d, %d stands at %.0f, %.0f\n", static_cast<int>(place), column, row, corner.x - left, corner.y - top);
            kept = kept && inside;
        }
        DistantMesh again;
        add_distant(again, place, column, row, true);
        twice = twice && same(mesh.solid, again.solid) && same(mesh.glow, again.glow);
    });
    check(whole, "all faces have four corners");
    check(low, "nothing reaches up to the rooms");
    check(kept, "everything stands in its own cell");
    check(twice, "and is the same every time");
}

void test_size() {
    constexpr size_t kMost = 420, kMean = 190;  // faces of one cell
    for (const Distance place : kPlaces) {
        size_t most = 0, all = 0;
        each_cell([&](Distance one, int, int, const DistantMesh& mesh) {
            if (one != place) return;
            const size_t faces = (mesh.solid.size() + mesh.glow.size()) / 4;
            most = std::max(most, faces);
            all += faces;
        });
        const size_t mean = all / (4 * kCells * kCells);
        if (most > kMost || mean > kMean) printf("place %d: %zu faces in a cell, %zu at most\n", static_cast<int>(place), mean, most);
        check(most <= kMost && mean <= kMean, "a cell has few faces");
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
