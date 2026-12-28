#include "view/gate_arch.h"

#include <algorithm>
#include <cmath>

#include "view/room_cells.h"

namespace beyond {

namespace {

// Distances are measured along the wall from the centre of the sill and inwards from its face. The slab over the door
// reaches further than the blocks beside it. A low object on the floor can stand under that end of the slab.
class Space {
public:
    explicit Space(const Door& door) : door_(door) {}

    void leave(double left, double top, double right, double bottom, bool tall) {
        const double a = door_.deep_of(left, top), b = door_.deep_of(right, bottom);
        const double start = door_.aside_of(left, top) - 16, end = door_.aside_of(right, bottom) - 16;
        const double beside = std::max(start, -end), in = -std::max(a, b);
        if (std::min(a, b) > Door::kDeep || in > 12 || beside > 28) return;
        const double size = std::max(beside / (tall ? 17.4 : 16.6), (in - 1.3) / (tall ? 5 : 3.8));
        most_ = std::min(most_, size);
    }
    void leave(const Rectangle& box, bool tall) { leave(box.left, box.top, box.right, box.bottom, tall); }
    int width() const { return static_cast<int>(std::floor(std::max(1.0, most_) * Door::kWide)); }

private:
    const Door& door_;
    double most_ = kGateSize;
};

}  // namespace

void fit_gates(RoomCells& cells, const RoomTiles& tiles, const std::vector<Rectangle>& furniture) {
    for (Doorway& doorway : cells.doorways) {
        Door& door = doorway.door;
        if (door.secret || door.veiled || door.status == Door::kUnused) continue;
        Space space(door);
        const auto leave = [&](int column, int row, int columns, int rows) {
            const double x = tiles.x + kTile * column, y = tiles.y + kTile * row;
            space.leave(x, y, x + kTile * columns, y + kTile * rows, true);
        };
        // The upper wall above a lower doorway carries carvings of its own. In a tall room its foot
        // is on top of the original beam, so the enlarged beam must leave it clear as well.
        for (const Hanging& item : cells.hangings) {
            if (!item.lower || door.lower) leave(item.column, item.row, item.columns(), item.rows());
        }
        for (const Pilaster& item : cells.pilasters) {
            if (!item.lower || door.lower) leave(item.column, item.row, item.columns(), item.rows());
        }
        for (const Rectangle& box : tiles.hung) {
            // A cut curtain on this door is part of it. Ignore it just as one ignores the door under an uncut one.
            if (std::abs(door.aside_of(box.left, box.top)) < 1 && std::abs(door.deep_of(box.left, box.top)) <= 32) continue;
            space.leave(box, true);
        }
        for (const Rectangle& box : tiles.chests) space.leave(box, false);
        for (const Rectangle& box : furniture) space.leave(box, false);
        for (const Doorway& other : cells.doorways) {
            if (&other == &doorway || door.lower != other.door.lower || other.door.secret || other.door.veiled) continue;
            if (door.across == other.door.across && door.down == other.door.down) {
                const double x = (door.x + other.door.x) / 2 + (door.across ? 12 : 16);
                const double y = (door.y + other.door.y) / 2 + (door.across ? 16 : 12);
                space.leave(x, y, x, y, true);
            } else leave(other.column, other.row, other.columns(), other.rows());
        }
        // Only the tiles near the jambs. A statue can stand against a wall where a tapestry could hang.
        const size_t area = static_cast<size_t>(tiles.columns * tiles.rows);
        for (int row = std::max(0, doorway.row - 4); row < std::min(tiles.rows, doorway.row + 8); row++) {
            for (int col = std::max(0, doorway.column - 3); col < std::min(tiles.columns, doorway.column + 7); col++) {
                const size_t at = static_cast<size_t>(row * tiles.columns + col);
                for (const int plane : {door.lower ? Props::kLower : Props::kUpper, Props::kOver}) {
                    const PropCell& cell = cells.props[at + area * static_cast<size_t>(plane)];
                    if (cell.hung || cell.inside || !cell.prop.stands()) continue;
                    const double x = tiles.x + col * kTile, y = tiles.y + (row + std::max(1, static_cast<int>(cell.prop.rows))) * kTile - cell.prop.gap;
                    space.leave(x, y - kTile, x + kTile, y, true);
                }
            }
        }
        door.gate = space.width();
    }
}

}  // namespace beyond
