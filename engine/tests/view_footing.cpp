// Where bodies touch a floor (view/footing.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/footing.h"
#include "view/matter.h"
#include "view/plants.h"
#include "view/solids.h"

using namespace beyond;

namespace {

constexpr float kFloor = static_cast<float>(kLowerFloor);

// All that stands on the lower floor of a room, in one row
struct Scenery {
    std::vector<Corner> of[Props::kKinds];
    std::vector<KerbBoard> timbers;

    // Upright from one place to another
    void side(float x, float y, float to_x, float to_y, float low, float high, uint8_t flags = 0) {
        const uint32_t colour = static_cast<uint32_t>(Matter::kStone | flags) << 24;
        for (const bool up : {true, false}) {
            for (const bool second : {up, !up}) {
                Corner corner;
                corner.x = second ? to_x : x, corner.y = second ? to_y : y, corner.z = kFloor + (up ? high : low), corner.colour = colour;
                of[Props::kBodies].push_back(corner);
            }
        }
    }
    void top(const Rectangle& at, float high) {
        for (const auto [x, y] : {std::pair{at.right, at.top}, {at.left, at.top}, {at.left, at.bottom}, {at.right, at.bottom}}) {
            Corner corner;
            corner.x = x, corner.y = y, corner.z = kFloor + high, corner.colour = static_cast<uint32_t>(Matter::kStone) << 24;
            of[Props::kBodies].push_back(corner);
        }
    }
    void block(const Rectangle& at, float low, float high) {
        side(at.left, at.top, at.right, at.top, low, high), side(at.right, at.top, at.right, at.bottom, low, high);
        side(at.right, at.bottom, at.left, at.bottom, low, high), side(at.left, at.bottom, at.left, at.top, low, high);
        top(at, high);
    }
    // One side of a stem. `leans`: the picture of its plant lies so many pixels further north than its place, and that is where its height comes from.
    void stem(PlantShape shape, double x, double y, double low, double high, int leans) {
        for (const bool up : {true, false}) {
            for (const bool second : {up, !up}) {
                PlantCorner corner;
                corner.shape = shape, corner.x = x + (second ? 1 : -1), corner.y = y, corner.high = leans;
                corner.z = static_cast<double>(kFloor) + (up ? high : low) - 0.6 * leans;
                of[Props::kPlants].push_back(corner.packed());
            }
        }
    }
    Footing footing(bool upper) const {
        Props props;
        props.rows = 1;
        props.kerb_boards = timbers;
        for (const std::vector<Corner>& corners : of) {
            for (int group = 0; group < Props::kGroups; group++) {
                props.starts.push_back(static_cast<uint32_t>(props.corners.size() / 4));
                if (group == Props::kOnLower) props.corners.insert(props.corners.end(), corners.begin(), corners.end());
            }
        }
        props.starts.push_back(static_cast<uint32_t>(props.corners.size() / 4));
        return find_footing(props, upper);
    }
};

bool is_at(const Footing::Side& side, float x, float y, float to_x, float to_y) {
    const auto near = [](float a, float b) { return std::fabs(a - b) < 0.1f; };
    return (near(side.left_x, x) && near(side.left_y, y) && near(side.right_x, to_x) && near(side.right_y, to_y)) ||
           (near(side.left_x, to_x) && near(side.left_y, to_y) && near(side.right_x, x) && near(side.right_y, y));
}
bool stands_at(const Footing& footing, float x, float y, float to_x, float to_y) {
    return std::any_of(footing.standing.begin(), footing.standing.end(), [&](const Footing::Side& side) { return is_at(side, x, y, to_x, to_y); });
}

void test_bodies() {
    Scenery scenery;
    scenery.block({10, 10, 30, 20}, 0, 12);
    scenery.block({50, 10, 60, 20}, 7, 12);
    const Footing footing = scenery.footing(false);
    check_same(static_cast<int>(footing.standing.size()), 4, "a box stands there with its four sides, and what hangs over the floor does not");
    check(stands_at(footing, 10, 20, 30, 20) && stands_at(footing, 10, 10, 10, 20), "its foot is where its sides are");
    check(footing.lying.empty(), "the top of a box does not lie on the floor");
    check(scenery.footing(true).standing.empty(), "nothing of that stands on the upper floor");
}

// What is round is made of rings, and the lowest one of a post is lower than a slab.
void test_low() {
    Scenery scenery;
    scenery.side(10, 10, 14, 10, 0, 1.6f), scenery.side(10, 10, 14, 10, 1.6f, 9);
    scenery.block({40, 10, 64, 26}, 0, 1.3f);
    const Footing footing = scenery.footing(false);
    check(stands_at(footing, 10, 10, 14, 10), "a post stands there with its lowest ring");
    check_same(static_cast<int>(footing.lying.size()), 1, "a slab lies there");
    check(!stands_at(footing, 40, 26, 64, 26), "and its sides are no walls against which earth is heaped");
    check_same(static_cast<int>(footing.standing.size()), 1, "nothing else stands there");
}

// The timbers of a kerb are as low as slabs, and the ground lies against them all the same.
void test_timbers() {
    Scenery scenery;
    KerbBoard board;
    board.from = 8, board.until = 54, board.beside = 20, board.lower = true;
    scenery.timbers.push_back(board);
    const Rectangle place = board.place(0, 0);
    scenery.top(place, KerbBoard::kHigh);
    const Footing footing = scenery.footing(false);
    check(footing.timbers.size() == 1 && footing.lying.empty(), "one lies along a wall, and is no slab");
    check(footing.standing.size() == 4 && stands_at(footing, place.left, place.bottom, place.right, place.bottom), "the ground knows of all its sides");
    check(scenery.footing(true).timbers.empty(), "there is none on the upper floor");
}

void test_soft() {
    Scenery scenery;
    scenery.side(10, 10, 30, 10, 0, 12, kLies);
    check(scenery.footing(false).standing.empty(), "nothing is heaped against light or shade");
}

void test_plants() {
    Scenery scenery;
    scenery.stem(PlantShape::kStave, 20, 30, 0, 5.5, 0);
    scenery.stem(PlantShape::kRib, 40, 30, 0, 6, 12);
    scenery.stem(PlantShape::kStave, 60, 30, 5, 9, 0);
    scenery.stem(PlantShape::kLeaf, 80, 30, 0, 4, 0);
    const Footing footing = scenery.footing(false);
    check(stands_at(footing, 19, 30, 21, 30), "the stem of a bush stands there");
    check(stands_at(footing, 39, 30, 41, 30), "a cactus stands where its place is, however far its picture leans");
    check_same(static_cast<int>(footing.standing.size()), 2, "neither a leaf nor a bough does");
}

}  // namespace

int main() {
    test_bodies();
    test_low();
    test_timbers();
    test_soft();
    test_plants();
    return result();
}
