#include "view/palisades.h"

#include <vector>

#include "view/chance.h"
#include "view/models.h"
#include "view/village_models.h"

namespace beyond {

namespace {

constexpr int kColumn = 18, kTop = 76, kMiddle = 77, kFoot = 78;  // where the sheet has the three tiles of a stake
constexpr int number_of(int row) { return row * Sheet::kColumns + kColumn; }

PropCell& cell_of(Props& props, int plane, int column, int row) {
    return props.cells[static_cast<size_t>((plane * props.height + row) * props.width + column)];
}

// How many tiles high the stake is that has its foot there, 0 if there is none. `take`: all of them are marked.
int rows_of(Props& props, int plane, int column, int foot, bool take) {
    if (column >= props.width) return 0;
    int rows = 0;
    for (int row = foot; row >= 0; row--) {
        PropCell* found = nullptr;
        for (const int on : {plane, static_cast<int>(Props::kOver)}) {
            PropCell& cell = cell_of(props, on, column, row);
            const bool is_part = row == foot ? cell.tile == number_of(kFoot) : cell.tile == number_of(kMiddle) || cell.tile == number_of(kTop);
            if (is_part && !cell.whole) found = &cell;
        }
        if (!found) break;
        found->whole = take;
        rows++;
        if (found->tile == number_of(kTop)) break;
    }
    return rows;
}

}  // namespace

void build_palisades(PropBuilder& builder, Props& props, bool fine) {
    for (int plane = 0; plane < Props::kOver; plane++) {
        for (int row = 0; row < props.height; row++) {
            for (int column = 0; column < props.width; column++) {
                const PropCell& cell = props.cell(plane, column, row);
                if (cell.tile != number_of(kFoot) || cell.whole) continue;
                const bool low = plane == Props::kLower;
                const double x = props.x + (column + 0.5) * kTile, y = props.y + (row + 1) * kTile, z = low ? kLowerFloor : 0;
                std::vector<Corner> corners;
                Modeller to(space_on_floor(x, y, z, 0, 0), fine, corners);
                const auto seed_of = [&](double at) { return static_cast<int>(chance(static_cast<int>(at), static_cast<int>(y), 152) * 4096); };
                const NextStake beside{rows_of(props, plane, column + 1, row, false), seed_of(x + kTile)};
                add_stake(to, rows_of(props, plane, column, row, true), seed_of(x), beside, props.snows);
                const int group = !low ? Props::kOnUpper : cell.cover ? Props::kReachingUp : Props::kOnLower;
                // Each has its own cap of snow. Nothing else of it is level.
                SnowCap cap;
                cap.level = 2;
                builder.add_body({group, row + 1, PropBuilder::kBodyTurn, y - 1, x}, corners, cap);
                builder.add_foot(row + 1, x, y - 3.5, z, kTile * 0.75, 5, 190, false);
            }
        }
    }
}

}  // namespace beyond
