#include "view/houses.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/burning.h"
#include "view/chance.h"
#include "view/house_door.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/season_leaves.h"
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

// How far the left edge of an opening is from this tile of the drawing.
int door_offset(const PropCell& cell) {
    if (cell.tile == tile_number(11, 87)) return 0;
    if (cell.decor == tile_number(14, 78) || cell.decor == tile_number(14, 86)) return kTile;
    return -1;
}

// What the uppermost row of the front shows there
void read_front(const Props& props, House& house) {
    const int plane = house.lower ? Props::kLower : Props::kUpper, row = house.top + house.rows;
    for (int at = 0; at < house.columns; at++) {
        const PropCell& cell = props.cell(plane, house.left + at, row);
        const int x = at * kTile;
        if (const int offset = door_offset(cell); offset >= 0) house.door = x + offset;
        if (cell.decor == tile_number(8, 82) || cell.decor == tile_number(8, 90)) house.windows.push_back(x + 12);
        if (cell.tile == tile_number(8, 88)) house.windows.push_back(x + 8);
        if (cell.decor == tile_number(13, 87)) house.jars.push_back(x + 4);
    }
}

// What falls from a tree onto a roof beside it. `own` tells one from the other, from 0 to 1.
House::FallenKind fallen_from(const Tree& tree, const Season& season, int variant, double own) {
    if (season.is(Season::kSpring) || season.is(Season::kAutumn)) {
        Tree there = tree;
        there.season = season;
        const SeasonLeaf leaf = SeasonCrown(there, variant).leaf(1, own);
        const PlantColours colours = leaf.colours;
        if (leaf.what == SeasonLeaf::kBlossom && colours == kWhiteColours) return House::kWhitePetal;
        if (leaf.what == SeasonLeaf::kBlossom) return colours == kRedColours ? House::kRedPetal : colours == kYellowColours ? House::kGoldenPetal : House::kPinkPetal;
        if (season.is(Season::kSpring)) return House::kLeaf;
        // What is still green does not fall.
        return colours == kOrangeLeaves ? House::kOrangeLeaf : colours == kCopperLeaves ? House::kCopperLeaf : colours == kRedLeaves || colours == kRedColours || colours == kPinkColours ? House::kRedLeaf : House::kGoldenLeaf;
    }
    if (!tree.blooms || own >= 0.75) return House::kLeaf;
    return tree.blossoms == kRedColours ? House::kRedPetal : tree.blossoms == kYellowColours ? House::kGoldenPetal : House::kPinkPetal;
}

// A few leaves and petals from what grows close beside a roof lie there behind its rim. In autumn they are many, and the wind brings some to every roof.
void find_fallen(const Props& props, House& house) {
    const bool autumn = props.season.is(Season::kAutumn);
    constexpr double kEnd = 9;                                           // from its corners,
    const double near = autumn ? 26 : 11, wide = autumn ? 46 : 22;       // and from the edge of a crown to that of the roof
    const int of_each = autumn ? 12 : 3, of_side = autumn ? 26 : 5;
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
        if (away > near || away < -tree->radius || y < kEnd || y > house.deep() - kEnd) continue;
        for (int i = 0; i < of_each && count[east] < of_side; i++, count[east]++) {
            const auto roll = [&](int which) { return chance(house.seed + at % 997, i, 240 + which); };
            const double in = Props::Roof::kFoot + 1.6 + (autumn ? 16 : 5) * roll(0) * roll(0);
            const House::FallenKind kind = fallen_from(*tree, props.season, season_variant(props.x + column * kTile, props.y + (row + piece.height) * kTile), roll(1));
            house.fallen.push_back({east ? house.wide() - in : in, std::clamp(y + (roll(2) - 0.5) * wide, kEnd, house.deep() - kEnd), kind});
        }
    }
    for (int i = 0; autumn && i < static_cast<int>(house.wide() * house.deep() / 420); i++) {
        const auto roll = [&](int which) { return chance(house.seed, i, 250 + which); };
        const double in = Props::Roof::kFoot + 1.6 + 7 * roll(0) * roll(0), along = roll(1);
        constexpr House::FallenKind kKinds[] = {House::kGoldenLeaf, House::kCopperLeaf, House::kOrangeLeaf, House::kGoldenLeaf, House::kRedLeaf};
        const House::FallenKind kind = kKinds[static_cast<size_t>(roll(2) * 4.99)];
        if (i % 3) house.fallen.push_back({i % 2 ? house.wide() - in : in, kEnd + along * (house.deep() - 2 * kEnd), kind});
        else house.fallen.push_back({kEnd + along * (house.wide() - 2 * kEnd), in + (i % 2 ? 10 * roll(3) : 0), kind});
    }
}

}  // namespace

// Only the last row of the vine, where its shoots hang over the doorway.
bool HouseDoor::above(const Props& props, int column, int row) {
    const int plane = props.is_on_lower(Props::kOver, column, row + 1 + House::kFrontRows) ? Props::kLower : Props::kUpper;
    for (int i = -3; i <= 1; i++) {
        const int offset = door_offset(props.cell(plane, column + i, row + 1));
        if (offset >= 0 && std::fabs(i * kTile + offset + kMiddle - kTile / 2) <= kHalf * size() + kTile / 2) return true;
    }
    return false;
}

// Those of one house go to bed one after the other: the parts of a golden ratio lie far from each other. Whoever lives below leaves is awake the whole night, and
// in a shop, where the lamps are lit first and put out last, everybody is.
double House::sleeps(size_t window) const {
    if (front == Front::kGolden && glow != kBright) return kNobody;
    const double all = (overgrown() ? 0 : chance(seed, 5, 231)) + 0.6180339887498949 * static_cast<double>(window);
    constexpr double kEarly = 0.4;  // less than are awake in the middle of the night (hours.cpp)
    return (all - std::floor(all)) * (open ? kEarly : 1);
}

double House::lantern(int which) const {
    for (int home = 0; home < Burning::kHomes; home++) {
        bool taken = false;
        for (size_t i = 0; i < windows.size(); i++) taken = taken || Burning::home_of(sleeps(i)) == home;
        if (!taken && which-- == 0) return Burning::last_with(home);
    }
    return 0;
}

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
            house.open = std::any_of(props.signs.begin(), props.signs.end(), [&](const Rectangle& sign) {
                const double x = (sign.left + sign.right) / 2 - house.x, y = (sign.top + sign.bottom) / 2 - props.y - row * kTile;
                return x > 0 && x < house.wide() && y > 0 && y < house.deep();
            });
            house.snows = props.snows;
            house.glow = props.evening ? House::kBright : props.snows ? House::kGolden : House::kFaint;
            read_front(props, house);
            if (!props.snows) find_fallen(props, house);
            houses.push_back(std::move(house));
        }
    }
    return houses;
}

double House::tall() { return AllAround::is_on() ? 1.5 : 1; }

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
    props.houses.push_back({static_cast<float>(house.x), static_cast<float>(house.y), static_cast<float>(house.x + house.wide()), static_cast<float>(house.y + house.deep())});
    ModelSpace space;
    space.corner = {house.x, house.y, house.z};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, House::tall()};
    const int foot = house.top + house.rows + House::kFrontRows, group = house.lower ? Props::kOnLower : Props::kOnUpper;
    const double line = props.y + foot * kTile;
    // Someone in the doorway stands before the wall and under the roof.
    std::vector<Corner> wall, roof;
    ModelSpace ground = space;
    ground.light = 0.90;
    ground.light_out = 0.01;
    Modeller top(space, fine, roof);
    add_front(ground, house, fine, wall);
    // Under the roof lies none.
    SnowCap cap;
    cap.much = [&](const Vector& at) {
        // Under the woven mats and the beam it stays dry. The mats themselves carry their own caps.
        if (AllAround::is_on() && house.front == House::Front::kPlaster && at.z > house.z + 12 * space.out.z) return 0.0;
        // The beam shelters the lintel. Snow on the sides of the arch would reach through the wall.
        if (AllAround::is_on() && house.door >= 0 && at.y <= house.y + house.deep() && std::fabs(at.x - house.x - house.door - HouseDoor::kMiddle) <= HouseDoor::kHalf * space.out.z + 3) return 0.0;
        return at.z < house.z + House::kWall - 1 ? 1.0 : 0.0;
    };
    builder.add_body({group, house.top + House::kFrontRows, PropBuilder::kFrontTurn, line, house.x, foot}, wall, cap);
    if (AllAround::is_on()) {
        std::vector<Corner> earth;
        Modeller below(space, fine, earth);
        add_ground(below, house);
        cap.much = [](const Vector&) { return 0.0; };
        builder.add_body({group, house.top + House::kFrontRows, PropBuilder::kSideTurn, line, house.x, foot}, earth, cap);
    }
    add_roof(top, house, roof);
    if (props.snows && !house.overgrown()) lay_snow_on(house, fine, roof);
    builder.add_body({group, foot, PropBuilder::kRoofTurn, line, house.x}, roof);
    if (AllAround::is_on() && house.door >= 0) {
        builder.add_plant({group, foot, PropBuilder::kFrontTurn, line, house.x}, herbs_on_sill(space, house, fine));
    }
    constexpr double kEach = 16;
    for (double x = kEach / 2; x < house.wide(); x += kEach) builder.add_foot(foot, house.x + x, line - 1.5, house.z, kEach * 0.62, 5, 190, false);
    return true;
}

}  // namespace beyond
