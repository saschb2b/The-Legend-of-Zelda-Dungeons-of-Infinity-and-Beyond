// The same door, enlarged about the middle of its foot. All lengths are in world pixels.
#pragma once

#include "view/door.h"
#include "view/modeller.h"

namespace beyond {

constexpr double kGateSize = 1.5;
constexpr double kGateCornice = 34.15;
constexpr double gate_high(double size) { return 22.6 * size; }
constexpr double gate_cut(double size) { return 10.5 * size; }
constexpr double gate_mouth(double size) { return 8.1 * size; }  // the inner edges of the quoins
constexpr double kGateHalf = 10.5;                           // after the step in the jambs

struct RoomCells;
struct RoomTiles;
void fit_gates(RoomCells& cells, const RoomTiles& tiles, const std::vector<Rectangle>& furniture);

// Build the ordinary frame first so even the modeller's choice and order of small faces are unchanged.
inline void enlarge_gate(const Vector& foot, std::vector<Corner>& body, double size, size_t first = 0) {
    for (size_t i = first; i < body.size(); i++) {
        Corner& corner = body[i];
        corner.x = static_cast<float>(foot.x + (corner.x - foot.x) * size);
        corner.y = static_cast<float>(foot.y + (corner.y - foot.y) * size);
        corner.z = static_cast<float>(foot.z + (corner.z - foot.z) * size);
    }
}

}  // namespace beyond
