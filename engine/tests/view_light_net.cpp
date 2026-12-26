// What the lit parts of a room give back to each other (view/light_net.h): a wall beside a red carpet gets red from it, and one far from it does not. What stands
// between them keeps it back, and a large room with its larger cells has about as much.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/light_net.h"

using namespace beyond;

namespace {

constexpr float kWall = 34;  // so high are walls
constexpr Colour kStone = {0.5f, 0.5f, 0.5f}, kRed = {0.6f, 0.08f, 0.08f};

// Tiles from the first to before the last
struct Part {
    int left, top, right, bottom;
    bool has(int column, int row) const { return column >= left && row >= top && column < right && row < bottom; }
};
constexpr Part kNothing = {0, 0, 0, 0}, kCarpet = {2, 12, 8, 20};  // beside the wall in the west

// A room of stone with walls around it that are two tiles thick, a carpet, and something as high as a man that stands on the floor
struct Hall {
    LightNet net;
    std::vector<float> values;

    Hall(int columns, int rows, const Part& carpet, const Part& thing) : net(columns, rows, 0, 0), values(net.size() * LightNet::kValues) {
        RoomHeights heights;
        heights.upper = HeightMap({0, 0, static_cast<float>(columns * kTile), static_cast<float>(rows * kTile)}, 0);
        CellGrid grid;
        grid.width = columns + 2 * kRim;
        grid.height = rows + 2 * kRim;
        grid.cells.assign(static_cast<size_t>(grid.width) * static_cast<size_t>(grid.height), kCellWall);
        const Part floor = {2, 2, columns - 2, rows - 2};
        for (int i = 0; i < columns * rows * kTile * kTile; i++) {
            const int x = i % (columns * kTile), y = i / (columns * kTile), column = x / kTile, row = y / kTile;
            const float high = !floor.has(column, row) ? kWall : thing.has(column, row) ? 30 : 0;
            heights.upper.rises[static_cast<size_t>(i)] = static_cast<int16_t>(static_cast<int>(high) * HeightMap::kSteps);
            if (floor.has(column, row)) grid.cell(column + kRim, row + kRim) = kCellCover | kCellInner;
        }
        const int tiles = net.tiles();
        for (int row = 0; row < net.rows(); row++) net.measure(heights, grid, false, row);
        for (int i = 0; i < static_cast<int>(net.size()); i++) {
            net.cells[static_cast<size_t>(i)].paint = carpet.has(i % net.columns() * tiles, i / net.columns() * tiles) ? kRed : kStone;
        }
        for (int row = 0; row < net.rows(); row++) net.link(row);
        net.find_edges();
    }
    // The same light on all that is level, and what comes back of it
    void light_floors() {
        std::vector<Colour> patches(net.size() * LightNet::kSides);
        net.shine(patches, net.all(), [](const LightNet::Place& place) { return place.side == LightNet::kTop ? Colour{1, 1, 1} : Colour{}; });
        net.gather(patches, net.all(), values);
        net.spread(values);
    }
    Colour at(int column, int row, LightNet::Face face) const {
        const float* const value = &values[net.at(column / net.tiles(), row / net.tiles()) * LightNet::kValues + static_cast<size_t>(face) * 3];
        return {value[0], value[1], value[2]};
    }
};

std::string told(const Colour& colour) { return std::to_string(colour.red) + ", " + std::to_string(colour.green) + ", " + std::to_string(colour.blue); }

void test_red() {
    for (const int side : {32, 64}) {
        const std::string room = " in a room of " + std::to_string(side) + " tiles";
        Hall hall(side, side, kCarpet, kNothing);
        hall.light_floors();
        check(hall.net.tiles() == (side > 32 ? 2 : 1), "how large the cells are" + room);
        const Colour beside = hall.at(2, 16, LightNet::kEast), wall = hall.at(1, 16, LightNet::kEast), across = hall.at(side - 3, 16, LightNet::kWest);
        check(beside.red > 0.15f, "light comes back to a wall beside a lit carpet" + room + ": " + told(beside));
        check(beside.red > 2 * beside.green && beside.red > 2 * beside.blue, "and it is red" + room + ": " + told(beside));
        check(std::fabs(wall.red - beside.red) < 0.05f && wall.red > 2 * wall.green, "the wall itself has the same" + room + ": " + told(wall));
        check(across.red > 0.15f && across.red < 1.1f * across.green, "the one on the other side has the grey of its floor" + room + ": " + told(across));
        const Colour south = hall.at(5, 21, LightNet::kSouth), north = hall.at(5, 10, LightNet::kSouth);
        check(north.red > 1.3f * north.green && south.red < 1.1f * south.green, "what faces the carpet has some of it, and what looks away from it none" + room + ": " + told(north) + "; " + told(south));
        size_t dark = 0;
        for (size_t i = 0; i < hall.net.size(); i++) {
            const float* const value = &hall.values[i * LightNet::kValues];
            dark += hall.net.cells[i].is_low && std::any_of(value + 3, value + LightNet::kValues, [](float part) { return part <= 0; });
        }
        check(dark == 0, "light comes back everywhere" + room + ", but for " + std::to_string(dark) + " places");
    }
}

// In the middle of a wide floor half of all that something upright sees is this floor.
void test_amount() {
    for (const int side : {32, 64}) {
        Hall hall(side, side, kNothing, kNothing);
        hall.light_floors();
        for (const LightNet::Face face : {LightNet::kEast, LightNet::kSouth, LightNet::kWest}) {
            const float much = hall.at(side / 2, side / 2, face).green;
            check(much > 0.20f && much < 0.26f, "a quarter of the light comes back from a floor that throws back half: " + std::to_string(much));
        }
        const float level = hall.at(side / 2, side / 2, LightNet::kLevel).green;
        check(level == 0, "and none to a floor beside which nothing is lit: " + std::to_string(level));
    }
}

// Behind something as high as a man there is no red.
void test_shade() {
    for (const int side : {32, 64}) {
        Hall open(side, side, kCarpet, kNothing), hidden(side, side, kCarpet, {8, 10, 10, 22});
        open.light_floors();
        hidden.light_floors();
        const Colour before = open.at(11, 16, LightNet::kWest), behind = hidden.at(11, 16, LightNet::kWest);
        check(before.red > 1.1f * before.green, "what looks at the carpet from some way off has a little of its red: " + told(before));
        check(behind.red < 1.03f * behind.green, "and none where something stands between them: " + told(behind));
        const LightNet::Place lamp = {40, 130, 20, LightNet::kTop}, place = {100, 130, 0, LightNet::kTop};
        check(open.net.sees(lamp, place, false) && !hidden.net.sees(lamp, place, false), "it stands before a lamp, too");
    }
}

}  // namespace

int main() {
    test_red();
    test_amount();
    test_shade();
    return result();
}
