// Both the shader and the fixed-eye room picture cut the same opening and dress the same leaves.
#pragma once

#include "view/doorways.h"
#include "view/gate_arch.h"
#include "view/sheet.h"

namespace beyond::DoorOpening {

// Of the drawing of a door: from one side of the opening to the other, and down to the floor.
constexpr double kLeft = 5.5, kRight = 26.5, kOver = 7, kOverAside = 5, kOverLow = 4, kBelow = 24.2;

inline Rectangle bounds(const Doorway& doorway, bool around) {
    // Along the wall the eye behind the player looks in over its upper edge as soon as the lintel has gone, so there it reaches behind the stones as well.
    const Door& door = doorway.door;
    const double high = door.gate ? doorway.frame.at(16, 0, 0).z - doorway.frame.at(16, Door::kDeep, 0).z : 1.0;
    const double over = door.gate ? Door::kDeep * (1 - (gate_high(door.scale()) + 1) / high) : doorway.frame.is_aside() ? kOverAside : doorway.frame.is_low() ? kOverLow : around ? kOverAside : kOver;
    const double half = gate_cut(door.scale()), left = door.gate ? 16 - half : kLeft, right = door.gate ? 16 + half : kRight;
    return {static_cast<float>(left), static_cast<float>(over), static_cast<float>(right), static_cast<float>(kBelow)};
}

// The tiles of a leaf in the sheet: the first of them for each wall.
struct Tiles {
    int column, line;
};
constexpr Tiles kShutters[] = {{70, 4}, {78, 4}, {78, 0}, {82, 0}}, kLocks[] = {{86, 0}, {86, 4}, {90, 0}, {94, 0}};
constexpr int kKindsTop = 4, kKindRows = 6;

inline int leaf_tile(const Doorway& doorway, bool locked, int column, int row) {
    const Tiles& first = (locked ? kLocks : kShutters)[doorway.frame.side()];
    return (kKindsTop + doorway.kind * kKindRows + first.line + row) * Sheet::kColumns + first.column + column;
}

}  // namespace beyond::DoorOpening
