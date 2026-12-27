// The walls themselves: a small room of every kind of floor, alone, as if somebody had cut it out of that. One of its walls stands out, so one sees both kinds
// of corners. In another state all of its floor is a lower one, and there are walls between that and the upper one, too. In the last one a wall has the crack
// that shows where a bomb opens it. A house has a wall between two parts of its floor instead, and a timber on that.
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "catalogue/gather.h"
#include "draw/tiles.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/wall_faces.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

constexpr int kThick = Walls::kDeep, kCeiling = 2;  // tiles, from the edge of the room on

constexpr int kHouseKinds = 3, kOfVillage = 5;  // The walls of houses come after those of all areas. Their tops have the stones of the village

// Where the sheet has the walls of a kind, and beside them those around its lower floor
struct Block {
    int column, row;
};
Block block_of(int kind, bool lower) {
    constexpr int kFirstRow = 4, kRows = 6, kLastLeft = 118, kLastTop = 88, kLower = 17, kHousesLeft = 101, kHousesTop = 76;
    if (kind >= kWallKinds) return {kHousesLeft, kHousesTop + (kind - kWallKinds) * kRows};
    return kind == kLastWalls ? Block{kLastLeft, kLastTop} : Block{lower * kLower, kFirstRow + kind * kRows};
}

// The tile that the game has there of a wall around all places that are `open`. 0: that is further away than a wall is thick.
template <typename Open>
uint32_t wall_tile(const Block& block, int column, int row, Open&& open) {
    const auto far = [&](int across, int down) {  // to the next open place on that way
        int steps = 1;
        while (steps <= kThick && !open(column + across * steps, row + down * steps)) steps++;
        return steps;
    };
    const auto tile = [&](int across, int down, uint32_t turned = 0) { return static_cast<uint32_t>((block.row + down) * Sheet::kColumns + block.column + across) | turned; };
    const int south = far(0, 1), north = far(0, -1), east = far(1, 0), west = far(-1, 0);
    // A corner that stands out, and a straight wall
    if (std::min(east, west) <= kThick && std::min(south, north) <= kThick) return tile(east <= kThick ? 14 - east : 13 + west, south <= kThick ? 3 - south : 2 + north);
    if (south <= kThick) return tile(6 + column % 2, 3 - south);
    if (north <= kThick) return tile(9 + column % 2, 1 + north);
    if (east <= kThick) return tile(9 - east, 3 + row % 2);
    if (west <= kThick) return tile(7 + west, row % 2);
    // A corner of the room. The game has one of them and turns it around.
    for (int down = 1; down <= kThick; down++) {
        for (int across = 1; across <= kThick; across++) {
            if (open(column + across, row + down)) return tile(3 - across, 3 - down);
            if (open(column - across, row + down)) return tile(3 - down, 3 - across, kTileTurned);
            if (open(column + across, row - down)) return tile(3 - across, 3 - down, kTileFlipped);
            if (open(column - across, row - down)) return tile(3 - across, 3 - down, kTileMirrored | kTileFlipped);
        }
    }
    return 0;
}

struct Chamber {
    static constexpr int kWide = 14;  // tiles of its floor
    int kind = 0;
    bool deep = false;  // it has only a lower floor
    bool cracked = false;

    bool is_house() const { return kind >= kWallKinds; }
    int high() const { return is_house() ? 16 : 8; }
    int around() const { return kCeiling + (deep ? 2 : 1) * kThick; }  // its floor
    int columns() const { return kWide + 2 * around(); }
    int rows() const { return high() + 2 * around(); }
    bool is_floor(int column, int row) const {
        constexpr int kBeside = 3;  // the wall that stands out
        const int x = column - around(), y = row - around();
        if (x < 0 || y < 0 || x >= kWide || y >= high()) return false;
        if (is_house()) return x >= kWide - kBeside - 2 || std::abs(2 * y + 1 - high()) >= 2 * kThick;  // as thick as two
        return deep || x < kBeside || x >= kWide - kBeside || y >= kThick;
    }
    // All that lies within the walls above
    bool is_open(int column, int row) const {
        const int edge = kCeiling + kThick;
        return deep ? column >= edge && row >= edge && column < columns() - edge && row < rows() - edge : is_floor(column, row);
    }
    uint32_t wall(int column, int row) const { return is_open(column, row) ? 0 : wall_tile(block_of(kind, false), column, row, [this](int x, int y) { return is_open(x, y); }); }
    uint32_t lower_wall(int column, int row) const {
        return !deep || is_floor(column, row) ? 0 : wall_tile(block_of(kind, true), column, row, [this](int x, int y) { return is_floor(x, y); });
    }
    uint32_t crack(int column, int row) const {
        constexpr int kFirst = 94, kBelow = 4, kSize = 2;  // where the sheet has it, beside the walls of that kind
        const int across = column - around(), down = row - around() + kSize;
        return cracked && across >= 0 && across < kSize && down >= 0 && down < kSize ? static_cast<uint32_t>((block_of(kind, false).row + kBelow + down) * Sheet::kColumns + kFirst + across) : 0;
    }
    uint32_t ceiling() const {
        const Block walls = block_of(kind, false);
        return static_cast<uint32_t>((walls.row + 2) * Sheet::kColumns + walls.column + 8);
    }
    Drawing drawing() const;
    void build(Built& to) const;
};

Drawing Chamber::drawing() const {
    std::vector<int> tiles, over;
    for (int row = 0; row < rows(); row++) {
        for (int column = 0; column < columns(); column++) {
            const uint32_t upper = wall(column, row);
            tiles.push_back(static_cast<int>(upper ? upper : lower_wall(column, row)));
            over.push_back(static_cast<int>(crack(column, row)));
        }
    }
    Drawing drawing = drawing_of(std::move(tiles), columns());
    drawing.over = std::move(over);
    drawing.stones = is_house() ? kOfVillage : kind;
    if (is_house()) drawing.beam = static_cast<int>(Sheet::beam_of(ceiling()));
    drawing.ceiling = static_cast<int>(ceiling());
    return drawing;
}

// Four corners of a room's model (wall_faces.h) as those of a body (solids.h). What shows the stones on the tops of walls finds them below the drawing.
void add_quad(const Corner* quad, double below, std::vector<Corner>& to) {
    constexpr float kStep = WallFaces::kRoof;
    constexpr double kFull = 255;
    for (const int which : {1, 0, 2, 3}) {
        Corner corner = quad[which];
        const float shows = std::floor((corner.u + kStep / 2) / kStep), matter = std::floor((corner.v + Relief::kMatter / 8) / Relief::kMatter);
        const double lit = (corner.colour >> 24) / kFull, open = (corner.colour >> 16 & 255) / kFull;
        const bool is_edge = shows >= 4 && std::fabs(lit - WallCourses::kOnEdge) < 1 / kFull;  // By that number the shader knows it.
        corner.u -= shows * kStep;
        corner.v -= matter * Relief::kMatter;
        if (static_cast<int>(shows) % 2) corner.v += static_cast<float>(below);
        corner.colour = (corner.colour & 0xffff) | static_cast<uint32_t>(open * (is_edge ? 1 : lit) * kFull + 0.5) << 16 | static_cast<uint32_t>(Matter::kStone) << 24;
        to.push_back(corner);
    }
}

void Chamber::build(Built& to) const {
    std::array<std::vector<uint32_t>, RoomTiles::kMaps> maps;
    RoomTiles tiles;
    tiles.columns = columns(), tiles.rows = rows();
    for (std::vector<uint32_t>& map : maps) map.resize(static_cast<size_t>(columns() * rows()));
    constexpr int kFloor = 44, kKinds = 12;  // the column of a plain one
    const uint32_t floor = static_cast<uint32_t>(block_of(std::min(kind, kKinds - 1), false).row * Sheet::kColumns + kFloor);
    for (size_t at = 0; at < maps[0].size(); at++) {
        const int column = static_cast<int>(at) % columns(), row = static_cast<int>(at) / columns();
        maps[RoomTiles::kWalls][at] = wall(column, row);
        maps[RoomTiles::kWallsLower][at] = lower_wall(column, row);
        maps[RoomTiles::kDecor][at] = crack(column, row);
        maps[deep ? RoomTiles::kFloorLower : RoomTiles::kFloor][at] = floor;
        if (!wall(column, row) && !is_open(column, row)) maps[RoomTiles::kCeiling][at] = ceiling();
    }
    for (size_t map = 0; map < maps.size(); map++) tiles.maps[map] = {maps[map].data(), columns(), rows()};
    const RoomCells cells = read_cells(Sheet(), tiles);
    const Relief relief = build_relief(cells.grid, {}, false);
    for (const Relief::Part& part : relief.parts) {
        if (part.layer != Relief::kSteep || part.pass == Relief::kBetween || part.pass == Relief::kHigher) continue;  // floors, and what lies there twice
        for (uint32_t face = part.first; face < part.first + part.count; face++) add_quad(&relief.corners[static_cast<size_t>(face) * 4], rows() * kTile, to.seen);
    }
    double lowest = 0;
    for (const Corner& corner : to.seen) lowest = std::min(lowest, static_cast<double>(corner.z));
    to.ground.at.z = lowest;
}

}  // namespace

void add_chambers(Bodies& to) {
    constexpr const char* kHouses[kHouseKinds] = {"of plaster", "of blue stone", "of red stone"};
    for (int kind = 0; kind < kWallKinds + kHouseKinds; kind++) {
        for (const Chamber& chamber : {Chamber{kind}, Chamber{kind, true}, Chamber{kind, false, true}}) {
            if (kind >= kLastWalls && (chamber.deep || chamber.cracked)) continue;  // which have neither
            Body body;
            body.key = "walls " + std::to_string(kind);
            body.state = chamber.is_house() ? kHouses[kind - kWallKinds] : chamber.deep ? "around a lower floor" : chamber.cracked ? "with a crack" : "";
            body.drawing = chamber.drawing();
            body.place = Body::kEncloses;
            body.build = [chamber](bool, Built& built) { chamber.build(built); };
            to.push_back(std::move(body));
        }
    }
}

}  // namespace beyond
