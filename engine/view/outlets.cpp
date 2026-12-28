#include "view/outlets.h"

#include <cstddef>
#include <cstdint>

#include "view/borders.h"
#include "view/free_pools.h"
#include "view/props.h"
#include "view/room_cells.h"

namespace beyond {

namespace {

// One floor of the room, with its edges and what lies free on it
class Edges {
public:
    Edges(const RoomTiles& tiles, std::vector<PropCell>& props, bool upper, std::vector<Outlet>& outlets)
        : tiles_(tiles), props_(props), upper_(upper), liquids_(FreePools::kinds(tiles, upper)), outlets_(outlets) {}

    // Every straight piece of an edge that has some all along one of its sides. `across`: from the west to the east
    void open(bool across) {
        const int lines = across ? tiles_.rows : tiles_.columns, tiles = across ? tiles_.columns : tiles_.rows;
        for (const int side : {-1, 1}) {
            for (int line = 0; line < lines; line++) {
                int first = 0;
                for (int at = 0; at <= tiles; at++) {
                    if (at < tiles && is_fed(at, line, across, side)) continue;
                    if (at - first >= 2) cut((first + at) / 2, line, across, side);
                    first = at + 1;
                }
            }
        }
    }

private:
    bool has(int column, int row) const { return column >= 0 && row >= 0 && column < tiles_.columns && row < tiles_.rows; }
    Prop& prop(int column, int row) const {
        const int plane = upper_ ? Props::kUpper : Props::kLower;
        return props_[static_cast<size_t>((plane * tiles_.rows + row) * tiles_.columns + column)].prop;
    }
    bool is_edge(int column, int row) const {
        if (!has(column, row)) return false;
        const Prop& here = prop(column, row);
        return here.shape == Prop::kLow && here.across >= Prop::kBorder && here.across < Prop::kRim;
    }
    bool is_wet(int column, int row) const { return has(column, row) && liquids_[static_cast<size_t>(row * tiles_.columns + column)] == FreePools::kFree; }
    bool is_fed(int at, int line, bool across, int side) const {
        const int column = across ? at : line, row = across ? line : at, right = across ? 1 : 0, down = across ? 0 : 1;
        return is_edge(column, row) && is_edge(column - right, row - down) && is_edge(column + right, row + down) && !is_edge(column + down * side, row + right * side) &&
            is_wet(column + down * side, row + right * side);
    }
    // Between that tile and the one before it
    void cut(int at, int line, bool across, int side) {
        prop(across ? at - 1 : line, across ? line : at - 1).at = across ? BorderTile::kEast : BorderTile::kSouth;
        prop(across ? at : line, across ? line : at).at = across ? BorderTile::kWest : BorderTile::kNorth;
        const auto along = static_cast<float>(at), beside = static_cast<float>(line) + 0.5f;
        outlets_.push_back({across ? along : beside, across ? beside : along, across ? 0 : side, across ? side : 0, upper_});
    }

    const RoomTiles& tiles_;
    std::vector<PropCell>& props_;
    const bool upper_;
    const std::vector<uint8_t> liquids_;
    std::vector<Outlet>& outlets_;
};

}  // namespace

std::vector<Outlet> open_outlets(const RoomTiles& tiles, std::vector<PropCell>& props) {
    std::vector<Outlet> outlets;
    for (const bool upper : {false, true}) {
        Edges edges(tiles, props, upper, outlets);
        for (const bool across : {false, true}) edges.open(across);
    }
    return outlets;
}

}  // namespace beyond
