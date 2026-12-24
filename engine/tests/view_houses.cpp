// The houses of the village (view/houses.h), what stands beside them under the open sky (view/village_models.h, view/palisades.h), and what
// stands inside of them (view/furniture.h). view_mines.cpp has the mines.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "draw/tiles.h"
#include "system_checks.h"
#include "view/atlas.h"
#include "view/bridges.h"
#include "view/furniture.h"
#include "view/houses.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/pieces.h"
#include "view/props.h"
#include "view/village_models.h"
#include "view/village_signs.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

void test_finding() {
    Room room;
    room.house(6, 4, 12, 6);
    room.house(20, 10, 10, 4);
    const std::vector<House> houses = find_houses(room.look());
    check_same(static_cast<int>(houses.size()), 2, "houses that are found");
    if (houses.size() != 2) return;
    const House& first = houses[0];
    check(first.left == 6 && first.top == 4 && first.columns == 12 && first.rows == 6, "one is as large as its roof");
    check(first.cover == House::Cover::kRed && first.front == House::Front::kPlaster && first.lower, "its tiles say what it is made of");
    check(first.door == 40 && first.windows == std::vector<int>{20, 76}, "and where its door and its windows are");
    check(is_near(first.x, kLeft + 48) && is_near(first.y, kTop + 48) && first.z == kLowerFloor, "it stands on the ground below its picture");
    check(first.seed != houses[1].seed, "one differs from the next");

    Room upper(true);
    upper.house(6, 4, 12, 6, Props::kUpper);
    const std::vector<House> above = find_houses(upper.look());
    check(above.size() == 1 && !above[0].lower && above[0].z == 0, "another stands on the upper floor");

    Room cut;
    cut.house(6, 26, 12, 6);
    check(find_houses(cut.look()).empty(), "one that the end of the room cuts off is not built");
}

void test_building() {
    Room room;
    room.house(6, 4, 12, 6);
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        const Props props = room.build(fine);
        const std::vector<Corner> all = bodies(props, Props::kOnLower);
        check(all.size() > 400, "a house is there" + way);
        check(std::all_of(all.begin(), all.end(), [](const Corner& corner) { return is_shade(corner) || is_painted(corner); }), "all of it has colours of its own" + way);
        const Extent size = extent_of(all);
        const double left = kLeft + 48, right = left + 96, foot = kTop + 96;
        check(size.left > left - 3 && size.right < right + 3 && size.front < foot + 4 && size.back > kTop + 46, "it is no larger than its picture" + way + told(size));
        check(is_near(size.low, kLowerFloor), "and stands on the ground" + way);
        check(size.high > kLowerFloor + House::kWall + 24 * Props::kRoofPitch, "with a chimney over its ridge" + way);

        // Somebody in its doorway
        const double behind = 6 * kTile - 1, inside = 11 * kTile, before = 12 * kTile + 1;
        check(bodies(props, Props::kOnLower, -1e6, behind).empty(), "who is behind it is drawn before it" + way);
        const std::vector<Corner> wall = bodies(props, Props::kOnLower, behind, inside), roof = bodies(props, Props::kOnLower, inside, before);
        check(!wall.empty() && !roof.empty() && wall.size() + roof.size() == all.size(), "who is in the doorway comes between its wall and its roof" + way);
        check(extent_of(wall).high < kLowerFloor + House::kWall + 0.5 && extent_of(roof).low > kLowerFloor + House::kWall - 4, "and the roof lies on the wall" + way);
        check(props.walls.size() == 1 && props.walls[0].foot == foot && props.walls[0].count * 4 == wall.size(), "it is known where the wall really stands" + way);
    }
    const Props props = room.build();
    int marked = 0;
    for (const PropCell& cell : props.cells) marked += cell.house;
    check_same(marked, 12 * 8, "tiles that are part of it");
    Spot spot;
    const double eaves = kLowerFloor + House::kWall;
    check(props.find_roof(kLeft + 96, kTop + 7 * kTile, spot) && is_near(spot.z, eaves + 24 * Props::kRoofPitch, 0.1), "what the game shows on its ridge is as high as that");
    check(props.find_roof(kLeft + 96, kTop + 10 * kTile - 0.01, spot) && is_near(spot.z, eaves, 0.1), "and at its eaves it is as low as these");
}

// Deep ones have more than one roof, and all of these are lower than one alone would be.
void test_roofs() {
    House house;
    house.columns = 14;
    house.rows = 18;
    const std::vector<Props::Roof> roofs = roofs_of(house);
    check(roofs.size() == 2 && roofs[0].back == 0 && is_near(roofs[1].front, house.deep()), "a deep house has one roof behind the other");
    check(roofs[0].front > roofs[1].back, "without a gap between them");
    for (const Props::Roof& roof : roofs) check(roof.front - roof.back < house.wide(), "each with its ridge from west to east");
    house.rows = 6;
    check_same(static_cast<int>(roofs_of(house).size()), 1, "roofs of a small one");
    house.cover = House::Cover::kPlanks;
    const Props::Roof gable = roofs_of(house)[0];
    check(is_near(gable.rise(1, 24), 24 * Props::kRoofPitch) && gable.rise(-1, 24) < 0 && gable.rise(20, 0) == 0, "one of planks is a gable");
}

void test_bodies() {
    int found = 0;
    for (const Piece& piece : kPieceTable) {
        const VillageBody* const body = find_village_body(piece.left, piece.top);
        if (!body) continue;
        found++;
        const std::string name = "the piece at " + std::to_string(piece.left) + ", " + std::to_string(piece.top);
        const double wide = piece.width * kTile * (piece.doubled ? 2 : 1), deep = (piece.height + piece.under) * kTile;
        std::vector<Corner> seeds[2];
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            body->model(to, 7);
            check(!corners.empty() && corners.size() % 4 == 0, name + " has a body");
            check(std::all_of(corners.begin(), corners.end(), is_painted), name + " has colours of its own");
            const Extent size = extent_of(corners);
            // A rail goes on into the posts beside it, also to the south.
            const bool goes_on = piece.left == 29 && piece.top == 84;
            check(size.left > -4 && size.right < wide + 4 && size.back > -1 && size.front < deep + (goes_on ? 10 : 2.5), name + " stays at its place" + told(size));
            check(size.low > -1.5, name + " does not sink into the ground");
            // As the tilted camera sees it: no higher than the picture of the game, so that nothing disappears behind it.
            double highest = 1e6;
            for (const Corner& corner : corners) highest = std::min(highest, corner.y * 0.829 - corner.z * 0.559);
            const bool is_below_lintel = piece.left == 30 && piece.top == 89;
            check(highest > -deep * 0.171 - 6 || is_below_lintel, name + " is as high as its picture");
            seeds[fine] = corners;
        }
        check(seeds[true].size() > seeds[false].size(), name + " has fewer faces for the lighter qualities");
        check(body->wide <= wide && body->x + body->wide / 2 <= wide + 4, name + " darkens the ground below itself");
    }
    check_same(found, 59, "pieces with a body of the village");
}

double top_of(const VillageBody& body, double x, double y) {
    std::vector<Corner> corners;
    Modeller to(space_on_floor(0, 0, 0, 0, 0), true, corners);
    body.model(to, 7);
    // The highest level face over that place
    double highest = -1;
    for (size_t at = 0; at + 4 <= corners.size(); at += 4) {
        const Extent face = extent_of({corners[at], corners[at + 1], corners[at + 2], corners[at + 3]});
        if (face.left <= x && face.right >= x && face.back <= y && face.front >= y && face.high - face.low < 0.8) highest = std::max(highest, face.high);
    }
    return highest;
}

// What lies on a table lies at the height that its piece has. So its body has to be as high.
void test_tables() {
    struct Table {
        int column, row;
        double x, y;  // a place on it where nothing stands
    };
    for (const Table& table : {Table{54, 76, 16, 12}, Table{58, 76, 22, 8}, Table{62, 76, 4, 16}, Table{66, 76, 12, 14}, Table{50, 86, 8, 8}, Table{120, 58, 16, 14}}) {
        const Piece* const piece = std::find_if(std::begin(kPieceTable), std::end(kPieceTable), [&](const Piece& one) { return one.left == table.column && one.top == table.row; });
        const VillageBody* const body = find_village_body(table.column, table.row);
        const std::string name = "the table at " + std::to_string(table.column) + ", " + std::to_string(table.row);
        check(body && piece != std::end(kPieceTable), name + " is there");
        if (!body || piece == std::end(kPieceTable)) continue;
        const SolidSpot spot = find_solid(piece->parts, piece->count_parts(), piece->height * kTile, table.x, table.y);
        const double y = piece->height * kTile - spot.north, high = top_of(*body, table.x, y);
        check(spot.kind == SolidSpot::kSolid && is_near(high, spot.rise, 1), name + " is as high as what lies on it: " + std::to_string(high) + " and " + std::to_string(spot.rise));
    }
}

void test_things_on_tables() {
    for (const Upon& upon : kUponTable) {
        if (upon.top >= 20 && upon.top < 28) continue;  // those of the prison and of the catacombs (view_models.cpp)
        const std::string name = "the thing at " + std::to_string(upon.left) + ", " + std::to_string(upon.top);
        const VillageBody* const body = find_table_thing(upon.left, upon.top);
        check(body != nullptr, name + " has a body");
        if (!body) continue;
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            body->model(to, 7);
            const Extent size = extent_of(corners);
            check(std::all_of(corners.begin(), corners.end(), is_painted), name + " has colours of its own");
            check(size.left > -2 && size.right < upon.width * kTile + 3 && size.back > -15 && size.front < 3 && size.low > -0.5 && size.high < 16, name + " is as large as its picture" + told(size));
        }
    }
}

// The level has some of them as in a mirror.
void test_mirrored_pieces() {
    Room room(true);
    constexpr int kSide = 4;
    for (int at = 0; at < kSide * kSide; at++) {
        room.put(Props::kUpper, 6 + at % kSide, 6 + at / kSide, 116 + at % kSide, 58 + at / kSide);
        room.put(Props::kUpper, 23 - at % kSide, 6 + at / kSide, 116 + at % kSide, 58 + at / kSide, true);
    }
    const Props props = room.build();
    int whole = 0, turned = 0;
    for (const PropCell& cell : props.cells) whole += cell.whole, turned += cell.whole && cell.prop.mirrored;
    check(whole == 32 && turned == 16, "one that is mirrored is as whole");
    const std::vector<Corner> all = bodies(props, Props::kOnUpper);
    double sum = 0, extent[2] = {0, 0};
    for (const Corner& corner : all) {
        const bool other = corner.x > kLeft + 15 * kTile;
        const double from_axis = corner.x - kLeft - 15 * kTile;
        sum += from_axis;
        extent[other] = std::max(extent[other], std::fabs(from_axis));
    }
    check(!all.empty() && is_near(extent[0], extent[1], 0.01), "and has the same form the other way round");
    Spot left, right;
    const double y = kTop + 6 * kTile + 20;
    check(props.find_spot(kLeft + 6 * kTile + 3, y, false, left) && props.find_spot(kLeft + 24 * kTile - 3, y, false, right) && left.z == right.z && left.z > 0, "what lies on one is as high");
}

// A till that the level has mirrored, on a counter.
void test_mirrored_things() {
    for (const bool mirrored : {false, true}) {
        Room room(true);
        for (int at = 0; at < 4 * 4; at++) room.put(Props::kUpper, 8 + at % 4, 8 + at / 4, 120 + at % 4, 58 + at / 4);
        for (int at = 0; at < 4; at++) {
            const int tile = (86 + at / 2) * Sheet::kColumns + 52 + at % 2, column = 9 + (mirrored ? 1 - at % 2 : at % 2);
            room.at(Props::kUpper, column, 8 + at / 2).upon = static_cast<uint16_t>(tile | (mirrored ? PropCell::kMirrored : 0));
        }
        const Props props = room.build();
        const Extent size = extent_of(bodies(props, Props::kOnUpper));
        check(size.high > 17 && size.high < 26, "a till stands on its table" + told(size));
    }
}

// Three rooms of the level where furniture stands close together.
void test_crowded_rooms() {
    constexpr int kOverCounter = 7;  // the tile layer that has the pieces
    {
        // A fireplace before a counter, whose tiles are below the upper half of its picture
        Room room(true);
        for (int at = 0; at < 4 * 4; at++) {
            const int column = 8 + at % 4, row = 8 + at / 4;
            if (at >= 8) {
                room.put(Props::kUpper, column, row, 72 + at % 4, 76 + at / 4);
                continue;
            }
            room.put(Props::kUpper, column, row, 83, 81 + at / 4);
            room.at(Props::kUpper, column, row).decor = static_cast<uint16_t>((76 + at / 4) * Sheet::kColumns + 72 + at % 4);
            room.at(Props::kUpper, column, row).over = kOverCounter + 1;
        }
        const Props props = room.build();
        const int taken = static_cast<int>(std::count_if(props.cells.begin(), props.cells.end(), [](const PropCell& cell) { return cell.shows_hung(kOverCounter); }));
        check(props.fires.size() == 1 && taken == 8, "a fireplace that stands before a counter is whole, and its picture does not lie on that");
    }
    {
        // A bookcase that has all of its tiles over the player but those of its foot
        Room room(true);
        room.put_all(Props::kOver, 8, 8, 6, 3, 74, 81);
        room.put_all(Props::kUpper, 8, 11, 6, 1, 74, 84);
        const Extent size = extent_of(bodies(room.build(), Props::kOnUpper));
        check(size.low > -0.1 && size.high > 30, "a bookcase stands on the floor that has its foot" + told(size));
    }
    {
        // A plate that has the place of four tiles of its table
        Room room(true);
        room.put_all(Props::kUpper, 8, 8, 4, 4, 54, 76);
        for (int at = 0; at < 4; at++) {
            PropCell& cell = room.at(Props::kUpper, 9 + at % 2, 8 + at / 2);
            cell = {};
            cell.cover = true;
            cell.upon = static_cast<uint16_t>((90 + at / 2) * Sheet::kColumns + 50 + at % 2);
        }
        std::vector<Corner> all = bodies(room.build(), Props::kOnUpper);
        const double table = extent_of(all).high;
        double plate = -1;
        for (const Corner& corner : all) {
            if (is_shade(corner)) plate = std::max<double>(plate, corner.z);
        }
        check(plate > 10 && table > plate && table < plate + 5, "and a plate lies on it all the same: " + std::to_string(plate) + " and " + std::to_string(table));
    }
}

// Fires that light a room burn where one sees them.
void test_fires() {
    int found = 0;
    for (const Piece& piece : kPieceTable) {
        const Hearth* const hearth = find_hearth(piece.left, piece.top);
        if (!hearth) continue;
        found++;
        Room room(true);
        room.put_all(Props::kUpper, 8, 8, piece.width, piece.height, piece.left, piece.top);
        const Props props = room.build();
        check_same(static_cast<int>(props.fires.size()), 1, "fires in one stove");
        if (props.fires.size() != 1) continue;
        const Props::Fire& fire = props.fires[0];
        const double left = kLeft + 8 * kTile, top = kTop + 8 * kTile, foot = top + piece.height * kTile;
        check(fire.x > left && fire.x < left + piece.width * kTile && fire.y > top && fire.y < foot + 4 && fire.z > 0 && fire.order == foot && fire.kind < RoomFire::kKinds, "and it burns there");
    }
    check_same(found, 5, "kinds of furniture with a fire");
}

// They have the size of the game's pictures.
void test_things() {
    for (const bool fine : {true, false}) {
        for (int frame = 0; frame < kStoreSigns; frame++) {
            const std::string name = "sign " + std::to_string(frame);
            ShapeFaces sign;
            add_village_thing(ThingShape::kStoreSign, frame, fine, sign);
            const Extent size = extent_of(sign.seen);
            check(std::all_of(sign.seen.begin(), sign.seen.end(), [](const Corner& corner) { return is_painted(corner) || is_shade(corner); }), name + " has colours of its own");
            check(size.left > -1 && size.right < 33 && size.right - size.left > 27, name + " is as wide as its picture");
            // The slope of the roof below it, whose foot is at 0
            check(size.front < 3 && size.back > -26 && size.high < 24 * Props::kRoofPitch + 12, name + " lies on the slope of a roof");
        }
        for (int frame = 0; frame < kHouseDoors; frame++) {
            ShapeFaces door;
            add_village_thing(ThingShape::kHouseDoor, frame, fine, door);
            const Extent size = extent_of(door.seen);
            check(size.left > -0.1 && size.right < 16.1 && size.low > -0.1 && size.high < 21 && size.front < -0.5 && size.back > -6, "a door fits into its opening" + told(size));
        }
    }
}

void test_fences() {
    Room room;
    for (int column = 8; column < 12; column++) {
        room.put(Props::kOver, column, 6, 18, 76);
        for (const int row : {7, 8}) room.put(row < 8 ? Props::kOver : Props::kLower, column, row, 18, 77);
        room.put(Props::kLower, column, 9, 18, 78);
    }
    const Props props = room.build();
    int whole = 0;
    for (const PropCell& cell : props.cells) whole += cell.whole;
    check_same(whole, 16, "tiles of four stakes");
    const Extent size = extent_of(bodies(props, Props::kOnLower));
    check(size.left > kLeft + 62 && size.right < kLeft + 98 && size.front < kTop + 80.5, "stakes stand side by side");
    check(size.high > kLowerFloor + 40, "and are higher than a man");
}

// One goes from west to east, and the other from north to south and on into the next room.
void test_bridges() {
    Room room;
    for (int i = 0; i < 12 * 8; i++) {
        const int column = i % 12, row = i / 12;
        room.put(Props::kLower, 4 + column, 4 + row, column == 0 ? 26 : column == 11 ? 29 : 27 + column % 2, 76 + (row < 2 ? row : row < 6 ? 2 : row - 3));
    }
    for (int i = 0; i < 8 * 10; i++) {
        const int column = i % 8, row = i / 8;
        room.put(Props::kLower, 20 + column, 22 + row, 30 + (column < 2 ? column : column < 6 ? 2 : column - 3), row == 0 ? 76 : 77 + row % 2);
    }
    const std::vector<Bridge> found = find_bridges(room.look(), Props::kLower);
    check_same(static_cast<int>(found.size()), 2, "bridges that are found");
    if (found.size() != 2) return;
    check(!found[0].along && found[0].begins && found[0].ends && found[0].columns == 12 && found[0].rows == 8, "one is whole");
    check(found[1].along && found[1].begins && !found[1].ends && found[1].rows == 10, "and the other goes on beyond the room");
    room.put(Props::kLower, 2, 20, 113, 36);
    room.put(Props::kLower, 1, 20, 113, 34);
    room.put(Props::kLower, 1, 21, 113, 35);
    for (const bool fine : {true, false}) {
        const Props props = room.build(fine);
        const auto part = [&](double left, double right) {
            std::vector<Corner> some;
            for (const Corner& corner : bodies(props, Props::kOnLower)) {
                if (corner.x > kLeft + left && corner.x < kLeft + right) some.push_back(corner);
            }
            return some;
        };
        const Extent whole = extent_of(part(26, 132)), other = extent_of(part(156, 228)), bank = extent_of(part(0, 26));
        check(whole.left > kLeft + 31 && whole.right < kLeft + 129 && whole.back > kTop + 32 && whole.front < kTop + 97, "it has its place");
        check(other.left > kLeft + 159 && other.right < kLeft + 225 && other.back > kTop + 176, "and so has the other");
        for (const Extent& one : {whole, other}) check(one.high > kLowerFloor + 10 && one.high < kLowerFloor + 16, "its rails are lower than whoever walks there");
        check(bank.high > kLowerFloor + 3 && bank.high < kLowerFloor + 9 && bank.low < kLowerFloor - 4, "stakes of a bank go down into the water");
        int left_over = 0;
        for (const PropCell& cell : props.cells) left_over += cell.prop.shape == Prop::kBuilt && !cell.whole;
        check_same(left_over, 0, "tiles of them that nobody has built");
        Spot spot;
        check(!props.find_spot(kLeft + 80, kTop + 60, true, spot) && !props.find_spot(kLeft + 20, kTop + 164, true, spot), "whoever is there stands on the ground");
    }
}

// Its picture is only one half. The other one is the same in a mirror.
void test_gate() {
    Room room;
    for (int i = 0; i < 18; i++) {
        room.put(Props::kOver, 10 + i % 6, 6 + i / 6, 30 + i % 6, 86 + i / 6);
        room.put(Props::kOver, 21 - i % 6, 6 + i / 6, 30 + i % 6, 86 + i / 6, true);
    }
    const Props props = room.build();
    int whole = 0;
    for (const PropCell& cell : props.cells) whole += cell.whole;
    check_same(whole, 36, "tiles of a lintel");
    const std::vector<Corner> all = bodies(props, Props::kOnLower);
    const Extent size = extent_of(all);
    check(size.left > kLeft + 79 && size.right < kLeft + 177 && size.right > kLeft + 170, "it is one stone over the whole way");
    check(size.low > kLowerFloor + 40, "high enough for everybody");
    check(bodies(props, Props::kOnLower, -1e6, 12.9 * kTile).empty() && !all.empty(), "and lies on columns that stand further south than its picture");
}

void test_paints() {
    const Pixels picture = PaintBox::picture();
    std::set<uint32_t> colours;
    for (int i = 0; i < PaintBox::kTops; i++) {
        const uint8_t* const at = &picture.rgba[static_cast<size_t>((i * PaintBox::kField + 2) * 4)];
        colours.insert(at[0] << 16 | at[1] << 8 | at[2]);
    }
    check(static_cast<int>(colours.size()) == PaintBox::kTops && picture.width == PaintBox::kColours * PaintBox::kField, "every paint is there once, and then those of the tops of walls");
    check(picture.width <= Atlas::kCanvasWidth && picture.height <= Atlas::kPaintsHeight, "and all of them fit on the canvas");
}

}  // namespace

int main() {
    test_finding();
    test_building();
    test_roofs();
    test_bodies();
    test_tables();
    test_things_on_tables();
    test_mirrored_pieces();
    test_mirrored_things();
    test_crowded_rooms();
    test_fires();
    test_things();
    test_fences();
    test_bridges();
    test_gate();
    test_paints();
    return result();
}
