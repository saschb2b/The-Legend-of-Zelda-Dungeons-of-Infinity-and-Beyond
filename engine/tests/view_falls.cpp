// Waterfalls: where their water goes when it leaves the wall (falls.h).
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/falls.h"

using namespace beyond;

namespace {

constexpr double kTop = 26, kBottom = -22;

// A brook that runs to the south, and the wall below its edge.
std::vector<FallRow> cliff() {
    std::vector<FallRow> rows = {{0, kTop}, {24, kTop}, {40, kTop}};
    for (double z = kTop - 6; z >= kBottom; z -= 6) rows.push_back({40 + (kTop - z) / 6, z});
    return rows;
}

void test_arc() {
    std::vector<FallRow> rows = cliff();
    const std::vector<FallRow> before = rows;
    const double further = throw_out(rows, 80);
    check(std::fabs(further - 32) < 1e-9 && std::fabs(rows.back().y - 80) < 1e-9, "water that is thrown out lands where the game's does");
    bool goes_on = true, is_before = true, bends = true;
    for (size_t i = 3; i < rows.size(); i++) {
        goes_on = goes_on && rows[i].y > rows[i - 1].y && rows[i].z == before[i].z;
        is_before = is_before && rows[i].y > before[i].y;
        bends = bends && (i < 4 || rows[i].y - rows[i - 1].y < rows[i - 1].y - rows[i - 2].y);
    }
    check(rows[1].y == 24 && rows[2].y == 40, "the brook on top stays where it is");
    check(goes_on && is_before && bends, "it leaves the wall in an arc that gets steeper on its way");

    std::vector<FallRow> close = cliff();
    check(throw_out(close, 44) == 0 && close.back().y == before.back().y, "a wall that reaches as far has its water running down on it");
}

void test_measures() {
    std::vector<FallRow> rows = cliff();
    throw_out(rows, 80);
    measure(rows);
    check(rows[2].along == 0 && rows[0].along < rows[1].along && rows[1].along < 0, "the way of the water begins at the edge");
    bool grows = true, is_unit = true;
    for (size_t i = 0; i < rows.size(); i++) {
        grows = grows && (i == 0 || rows[i].along > rows[i - 1].along);
        is_unit = is_unit && std::fabs(std::hypot(rows[i].south, rows[i].up) - 1) < 0.01;
    }
    check(grows && is_unit, "and gets longer with each row, which faces away from the wall");
    check(rows[0].up > 0.99 && rows.back().south > 0.7, "a brook faces up, and what falls looks at us");
}

}  // namespace

int main() {
    test_arc();
    test_measures();
    return result();
}
