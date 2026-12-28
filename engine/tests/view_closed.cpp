// An eye that goes around a body (view/all_around.h) never looks into it: next to nothing of what it sees is the inner side of a wall.
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/chest.h"
#include "view/forms.h"
#include "view/furniture.h"
#include "view/hedge_walls.h"
#include "view/sheet.h"
#include "view/thing_shapes.h"
#include "view/village_models.h"
#include "view_bodies.h"
#include "view_scenery.h"

#include "tests/model_pack.h"

using namespace beyond;

namespace {

// From all sides, a little above the floor and from high above
void check_closed(const Corners& corners, const std::string& name, double allowed = 40) {
    constexpr int kSides = 8;
    double most = 0;
    int from = 0;
    for (int side = 0; side < kSides; side++) {
        for (const double high : {0.30, 0.80}) {
            const double inner = Sight(corners, side * Sight::kWhole / kSides, high).inner();
            if (inner > most) most = inner, from = side * 360 / kSides;
        }
    }
    check(!corners.empty() && most <= allowed, name + " is closed from all sides: " + std::to_string(std::lround(most)) + " of 1000 are open at " + std::to_string(from) + " degrees");
}

std::string place_of(int column, int row) { return std::to_string(column) + ", " + std::to_string(row); }

// The furniture of dungeons and houses, and what lies on it
void test_furniture() {
    constexpr int kFine = 3, kSheet = 256;
    std::set<const VillageBody*> done;
    int kinds = 0;
    const auto test_body = [&](const VillageBody* body, const std::string& name) {
        if (!done.insert(body).second) return;
        check_closed(build(true, [&](Modeller& to) { body->model(to, kFine); }), name);
        kinds++;
    };
    const auto test_model = [&](Model model, const std::string& name) {
        if (!model) return;
        check_closed(build(true, model), name);
        kinds++;
    };
    for (int row = 0; row < kSheet; row++) {
        for (int column = 0; column < kSheet; column++) {
            const VillageBody* body = nullptr;
            for (const auto find : {find_table, find_bed, find_shelf, find_stove, find_heavy}) body = body ? body : find(column, row);
            if (body) test_body(body, "the furniture at " + place_of(column, row));
            else test_model(find_piece_model(column, row), "the piece at " + place_of(column, row));
            if (const VillageBody* const thing = find_table_thing(column, row)) test_body(thing, "what lies at " + place_of(column, row));
            else test_model(find_upon_model(column, row), "what lies at " + place_of(column, row));
        }
    }
    check(kinds > 130, "all of them were looked at: " + std::to_string(kinds));
}

// All that this eye sees of a thing is in the list of what is drawn. What is in the other one only throws a shadow.
void test_things() {
    for (const Form& form : kFormTable) {
        const std::string object = form.object;
        // These hang before a front, and nobody comes behind them.
        const bool hangs = form.shape == ThingShape::kStoreSign || form.shape == ThingShape::kHouseDoor || form.shape == ThingShape::kArcadePorch;
        if (form.shape == ThingShape::kNone || hangs) continue;
        SolidPlace place;
        place.rows = form.rows();
        ShapeFaces faces;
        if (form.shape == ThingShape::kRoller) add_roller(form.width, form.height, static_cast<double>(form.turned) / Form::kTurns, form.frame, place, kFineShapes, faces);
        else add_shape(form.shape, place, kFineShapes, faces, form.frame);
        check_closed(faces.seen, object + ", shape " + std::to_string(static_cast<int>(form.shape)) + ",", form.shape == ThingShape::kClawMachine ? 50 : 40);  // One looks into that through its glass.
    }
    for (const ChestKind& kind : kChestTable) {
        for (const double open : {0.0, 0.5, 1.0}) {
            ShapeFaces faces;
            add_chest(kind, open, faces);
            check_closed(faces.seen, std::string(kind.sprite) + (open > 0 ? open < 1 ? ", half open," : ", open," : ""));
        }
    }
}

// What stands in the village. The meshes of a room go around each face, and those of a Modeller row by row.
void test_village() {
    const auto test = [](const Room& room, const std::string& name, Props::Group group = Props::kOnLower, double allowed = 10) {
        for (const bool fine : {true, false}) {
            const Corners all = bodies(room.build(fine), group);
            Corners kept;
            for (size_t first = 0; first + 4 <= all.size(); first += 4) {
                if (is_shade(all[first])) continue;
                kept.insert(kept.end(), {all[first], all[first + 1], all[first + 3], all[first + 2]});
            }
            check_closed(kept, name + (fine ? "" : ", in the lighter qualities,"), allowed);
        }
    };
    Room house, shop, hut, gate;
    house.house(6, 4, 12, 8);
    test(house, "a house");
    shop.shop(6, 4, 12, 6);
    test(shop, "the shop of the jeweller");
    hut.hut(6, 4);
    test(hut, "the hut");
    for (int i = 0; i < 18; i++) {
        gate.put(Props::kOver, 10 + i % 6, 6 + i / 6, 30 + i % 6, 86 + i / 6);
        gate.put(Props::kOver, 21 - i % 6, 6 + i / 6, 30 + i % 6, 86 + i / 6, true);
    }
    test(gate, "the gate");
    // A counter like an L: which tiles of its sheet lie beside each other
    constexpr int kCounter[5][5][2] = {{{2, 0}, {4, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{1, 1}, {0, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {{1, 1}, {0, 2}, {3, 0}, {3, 0}, {4, 0}},
                                       {{2, 1}, {3, 1}, {3, 1}, {3, 1}, {4, 1}}, {{2, 2}, {3, 2}, {3, 2}, {3, 2}, {4, 2}}};
    Room counter(true);
    for (int row = 0; row < 5; row++) {
        for (int column = 0; column < 5; column++) {
            const auto& [from_column, from_row] = kCounter[row][column];
            if (from_column >= 0) counter.put(Props::kUpper, 8 + column, 9 + row, 80 + from_column, 80 + from_row);
        }
    }
    test(counter, "the counter of a shop", Props::kOnUpper, 20);
    constexpr int kSeed = 3, kSheet = 256;
    int kinds = 0;
    for (int row = 0; row < kSheet; row++) {
        for (int column = 0; column < kSheet; column++) {
            const VillageBody* body = find_village_body(column, row);
            const bool guardian = column == 36 && row == 87, post = column == 30 && row == 89;  // on the post lies the lintel of the gate
            if (!body || guardian || post) continue;
            check_closed(build(true, [&](Modeller& to) { body->model(to, kSeed); }), "what stands in the village at " + place_of(column, row));
            kinds++;
        }
    }
    check(kinds > 5, "many things stand in the village: " + std::to_string(kinds));
}

// The stones below a hedge lie only on the sides on which it ends, and look out from there.
void test_hedge_walls() {
    const auto wall = [](bool north, bool east, bool south, bool west) {
        HedgeTile tile{32, 40, 13.2, 13.2};
        tile.open[HedgeTile::kNorth] = north, tile.open[HedgeTile::kEast] = east, tile.open[HedgeTile::kSouth] = south, tile.open[HedgeTile::kWest] = west;
        return build(true, [&](Modeller& to) { add_hedge_wall(to, tile); });
    };
    constexpr double kDeep = 2.2, kHigh = HedgeTile::kStones + 0.1;
    check(wall(false, false, false, false).empty(), "in the middle of a hedge there are no stones");
    const Corners north = wall(true, false, false, false), east = wall(false, true, false, false), south = wall(false, false, true, false), west = wall(false, false, false, true);
    const auto lie = [](const Corners& corners, const Bounds& bounds) { return !corners.empty() && bounds.have(corners); };
    check(lie(north, {{0, 0, 0}, {kTile, kDeep, kHigh}}) && lie(south, {{0, kTile - kDeep, 0}, {kTile, kTile, kHigh}}), "they lie along its north and south side,");
    check(lie(west, {{0, 0, 0}, {kDeep, kTile, kHigh}}) && lie(east, {{kTile - kDeep, 0, 0}, {kTile, kTile, kHigh}}), "and along its east and west side");
    constexpr double kLow = 0.05;
    int side = 0;
    for (const Corners& corners : {south, east, north, west}) {
        const double turn = side++ * Sight::kWhole / 4;
        check(Sight(corners, turn, kLow).inner() < 10 && Sight(corners, turn + Sight::kWhole / 2, kLow).inner() > 500, "stones look away from their hedge, side " + std::to_string(side));
    }
}

}  // namespace

int main() {
    open_models();
    AllAround::set(true);
    test_furniture();
    test_things();
    test_village();
    test_hedge_walls();
    return result();
}
