#include "view/houses.h"

#include <algorithm>
#include <iterator>

#include "view/chance.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/sheet.h"

namespace beyond {

namespace {

// Where the sheet has the roof of each kind, and the fronts below them, in tiles
struct Covered {
    uint8_t left, top, width, height;
    House::Cover cover;
};
constexpr Covered kCovered[] = {{0, 76, 7, 6, House::Cover::kBlue}, {7, 76, 7, 6, House::Cover::kRed}, {18, 79, 7, 6, House::Cover::kGreen}, {0, 84, 7, 6, House::Cover::kGolden},
                                {11, 82, 3, 3, House::Cover::kPlanks}, {7, 84, 4, 4, House::Cover::kLeaves}};
struct Fronted {
    uint8_t left, top, width;
    House::Front front;
};
constexpr Fronted kFronted[] = {{0, 82, 7, House::Front::kPlaster}, {11, 85, 3, House::Front::kRubble}, {7, 88, 4, House::Front::kBlocks}, {11, 87, 2, House::Front::kBlocks},
                                {0, 90, 7, House::Front::kGolden}};
constexpr int tile_number(int column, int row) { return row * Sheet::kColumns + column; }

const Covered* cover_of(const PropCell& cell) {
    const int column = cell.tile % Sheet::kColumns, row = cell.tile / Sheet::kColumns;
    const auto found = std::find_if(std::begin(kCovered), std::end(kCovered), [&](const Covered& one) {
        return column >= one.left && column < one.left + one.width && row >= one.top && row < one.top + one.height;
    });
    return cell.prop.is_top() && found != std::end(kCovered) ? found : nullptr;
}
const Fronted* front_of(const PropCell& cell) {
    const auto found = std::find_if(std::begin(kFronted), std::end(kFronted), [&](const Fronted& one) {
        return cell.tile >= tile_number(one.left, one.top) && cell.tile < tile_number(one.left + one.width, one.top);
    });
    return cell.prop.shape == Prop::kFront && found != std::end(kFronted) ? found : nullptr;
}

// What the uppermost row of the front shows there
void read_front(const Props& props, House& house) {
    const int plane = house.lower ? Props::kLower : Props::kUpper, row = house.top + house.rows;
    for (int at = 0; at < house.columns; at++) {
        const PropCell& cell = props.cell(plane, house.left + at, row);
        const int x = at * kTile;
        if (cell.decor == tile_number(14, 78) || cell.decor == tile_number(14, 86)) house.door = x + kTile;
        if (cell.tile == tile_number(11, 87)) house.door = x;
        if (cell.decor == tile_number(8, 82) || cell.decor == tile_number(8, 90)) house.windows.push_back(x + 12);
        if (cell.tile == tile_number(8, 88)) house.windows.push_back(x + 8);
        if (cell.decor == tile_number(13, 87)) house.jars.push_back(x + 4);
    }
}

// A few leaves and petals from what grows close beside a roof lie there behind its rim.
void find_fallen(const Props& props, House& house) {
    constexpr double kNear = 11, kEnd = 9;  // from the edge of a crown to that of the roof, and from its corners
    constexpr int kOfEach = 3, kOfSide = 5;
    int count[2] = {};
    for (int at = 0; at < static_cast<int>(props.cells.size()); at++) {
        const Prop& prop = props.cells[static_cast<size_t>(at)].prop;
        if (prop.shape != Prop::kStand || !prop.piece || prop.at) continue;
        const Piece& piece = kPieceTable[prop.piece - 1];
        const Tree* const tree = find_tree(piece.left, piece.top);
        if (!tree || tree->kind == Tree::kCactus) continue;
        const int column = at % props.width, row = at / props.width % props.height;
        const double x = props.x + column * kTile + tree->middle - house.x, y = props.y + (row + piece.height) * kTile - tree->stands - house.y;
        const bool east = x > house.wide() / 2;
        const double away = (east ? x - house.wide() : -x) - tree->radius;
        if (away > kNear || away < -tree->radius || y < kEnd || y > house.deep() - kEnd) continue;
        for (int i = 0; i < kOfEach && count[east] < kOfSide; i++, count[east]++) {
            const auto roll = [&](int which) { return chance(house.seed + at % 997, i, 240 + which); };
            const double in = Props::Roof::kFoot + 1.6 + 5 * roll(0) * roll(0);
            const bool petal = tree->blooms && roll(1) < 0.75;
            const uint8_t from = !petal ? 0 : tree->blossoms == kRedColours ? 2 : tree->blossoms == kYellowColours ? 3 : 1;
            house.fallen.push_back({east ? house.wide() - in : in, std::clamp(y + (roll(2) - 0.5) * 22, kEnd, house.deep() - kEnd), from});
        }
    }
}

}  // namespace

std::vector<House> find_houses(const Props& props) {
    std::vector<House> houses;
    const auto covered = [&](int column, int row) { return cover_of(props.cell(Props::kOver, column, row)); };
    // Whether the roof to the west of a tile goes on there. Two that share a wall end and begin with the outermost columns of their drawing. That of leaves
    // has none.
    const auto goes_on = [&](int column, int row) {
        const Covered* const cover = covered(column, row);
        const auto place = [&](int at) { return props.cell(Props::kOver, at, row).tile % Sheet::kColumns - cover->left; };
        return cover && covered(column - 1, row) == cover && (cover->cover == House::Cover::kLeaves || place(column) > 0 || place(column - 1) < cover->width - 1);
    };
    for (int row = 0; row < props.height; row++) {
        for (int column = 0; column < props.width; column++) {
            const Covered* const cover = covered(column, row);
            if (!cover || goes_on(column, row) || covered(column, row - 1) == cover) continue;
            House house;
            house.left = column;
            house.top = row;
            house.columns = 1;
            while (goes_on(column + house.columns, row)) house.columns++;
            while (covered(column, row + house.rows) == cover) house.rows++;
            const int below = row + house.rows;
            house.cover = cover->cover;
            house.lower = props.is_on_lower(Props::kOver, column, below + House::kFrontRows);
            const Fronted* const front = front_of(props.cell(house.lower ? Props::kLower : Props::kUpper, column, below));
            // One without a front of its own, or that the room's edge cuts off, stays as the tiles have it.
            if (!front || house.columns < 8 || house.rows < 4 || below + House::kFrontRows > props.height) continue;
            house.front = front->front;
            house.x = props.x + column * kTile;
            house.y = props.y + (row + House::kFrontRows) * kTile;
            house.z = house.lower ? kLowerFloor : 0;
            house.seed = static_cast<int>(chance(column, row, props.width) * 4096);
            house.glow = props.evening ? House::kBright : props.snows ? House::kGolden : House::kFaint;
            read_front(props, house);
            if (!props.snows) find_fallen(props, house);
            houses.push_back(std::move(house));
        }
    }
    return houses;
}

bool build_house(PropBuilder& builder, Props& props, int number, bool fine) {
    const std::vector<House> houses = find_houses(props);
    if (number >= static_cast<int>(houses.size())) return false;
    const House& house = houses[static_cast<size_t>(number)];
    const int over = Props::kOver, plane = house.lower ? Props::kLower : Props::kUpper;
    for (int at = 0; at < house.columns * (house.rows + House::kFrontRows); at++) {
        const int row = at / house.columns;
        props.cells[static_cast<size_t>(((row < house.rows ? over : plane) * props.height + house.top + row) * props.width + house.left + at % house.columns)].house = true;
    }
    for (Props::Roof roof : roofs_of(house)) {
        roof.left += house.x;
        roof.right += house.x;
        roof.back += house.y;
        roof.front += house.y;
        props.roofs.push_back(roof);
    }
    ModelSpace space;
    space.corner = {house.x, house.y, house.z};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    const int foot = house.top + house.rows + House::kFrontRows, group = house.lower ? Props::kOnLower : Props::kOnUpper;
    const double line = props.y + foot * kTile;
    // Someone in the doorway stands before the wall and under the roof.
    std::vector<Corner> wall, roof;
    ModelSpace ground = space;
    ground.light = 0.90;
    ground.light_out = 0.01;
    Modeller walls(ground, fine, wall), top(space, fine, roof);
    add_front(walls, house, wall);
    builder.add_body({group, house.top + House::kFrontRows, PropBuilder::kFrontTurn, line, house.x, foot}, wall);
    add_roof(top, house, roof);
    if (props.snows && !house.overgrown()) lay_snow_on(house, fine, roof);
    builder.add_body({group, foot, PropBuilder::kRoofTurn, line, house.x}, roof);
    constexpr double kEach = 16;
    for (double x = kEach / 2; x < house.wide(); x += kEach) builder.add_foot(foot, house.x + x, line - 1.5, house.z, kEach * 0.62, 5, 190, false);
    return true;
}

}  // namespace beyond
