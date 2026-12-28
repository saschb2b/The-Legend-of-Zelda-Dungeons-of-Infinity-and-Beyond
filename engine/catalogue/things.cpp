// The things of the game that have a body (forms.h, chest.h), as solid_things.cpp builds them.
#include <string_view>
#include <utility>

#include "catalogue/gather.h"
#include "view/arcade_furniture.h"
#include "view/arcade_machines.h"
#include "view/carvings.h"
#include "view/chest.h"
#include "view/flora.h"
#include "view/forms.h"
#include "view/pot_paint.h"
#include "view/pots.h"
#include "view/props.h"
#include "view/pumpkins.h"
#include "view/switch_walls.h"
#include "view/village_signs.h"

namespace beyond {

namespace {

Build built_as(const Form& form) {
    return [form](bool fine, Built& built) {
        SolidPlace place;
        place.y = place.rows = form.rows();
        place.flags = form.flags;
        place.mirrored = form.mirrored ? form.width : 0;
        add_solids(form.parts, form.count_parts(), place, built.solid);
        place.x = place.u = form.aside;
        if (is_arcade_machine(form.shape) || is_arcade_furniture(form.shape)) place.scene = form.frame;
        const int detail = fine ? kFineShapes : kCoarseShapes;
        if (form.shape == ThingShape::kRoller) add_roller(form.width, form.height, static_cast<double>(form.turned) / Form::kTurns, form.frame, place, detail, built.shape);
        else if (form.shape == ThingShape::kSwitchWall) add_switch_wall({form.width, form.height, (form.turned & 1) != 0, (form.turned & 2) != 0, form.frame}, place, fine, built.shape);
        else if (form.shape == ThingShape::kStoreSign || form.shape == ThingShape::kHouseDoor) add_village_thing(form.shape, form.frame, fine, built.shape);
        else add_shape(form.shape, place, detail, built.shape, form.frame);
    };
}

// The ball that a bush is, and the flowers that take its place. Every area has leaves of its own.
void add_bushes(Bodies& to, const Body& like, const Form& form) {
    const bool blooms = form.frame == kFlowersFrame;
    for (int floor = 1; floor <= kFloorKinds; floor++) {
        const Flora& flora = flora_of(floor);
        const Tree& tree = blooms ? flora.flowers : flora.bush;
        for (const bool snows : {false, true}) {
            if (snows && area_of(floor - 1) != std::string("village")) continue;
            Body plant = like;
            plant.state = snows ? "in winter" : area_of(floor - 1);
            plant.drawing.y = -form.rows();
            plant.build = [&flora, tree, snows](bool fine, Built& built) {
                Tree own = tree;
                own.snows = snows;
                built.flora = &flora;
                built.plants = (fine ? grow_tree(own, 0) : grow_net(own, 0)).crown;
            };
            to.push_back(std::move(plant));
        }
    }
}

// The drawings of those whose object has none of its own, or is several bodies. These are also told apart by them: a new one needs a line here.
const char* sprite_of(const Form& form) {
    constexpr std::pair<ThingShape, const char*> kSprites[] = {
        {ThingShape::kCabinet, "sArcade"}, {ThingShape::kPokerCabinet, "sArcade_Poker"}, {ThingShape::kTelevision, "sArcade_ShredderTV"}, {ThingShape::kArcadePorch, "sNovaArcade_Porch"},
        {ThingShape::kPinball, "sNovaArcade_Pinball"}, {ThingShape::kRacer, "sNovaArcade_Racer"}, {ThingShape::kRacerSeat, "sNovaArcade_Seat"}, {ThingShape::kDanceStage, "sNovaArcade_Stage"},
        {ThingShape::kBallRain, "sNovaArcade_Rain"}, {ThingShape::kRoundTable, "sNovaArcade_Table"}, {ThingShape::kSmallTable, "sNovaArcade_SmallTable"}, {ThingShape::kStool, "sNovaArcade_Stool"},
        {ThingShape::kPrizes, "sNovaArcade_Prizes"}, {ThingShape::kFairyPost, "sNovaArcade_Post"}, {ThingShape::kBellTower, "sNovaFair_Tower"}, {ThingShape::kTowerBell, "sNovaFair_Bell"},
        {ThingShape::kTowerPuck, "sNovaFair_Puck"}, {ThingShape::kCuccoRide, "sNovaFair_Ride"}, {ThingShape::kCuccoWing, "sNovaFair_Wing"},
    };
    if (form.object == std::string_view("oItem_TreasureBlock")) return "sItem_TreasureBlock";
    for (const auto& [shape, sprite] : kSprites) {
        if (shape == form.shape) return sprite;
    }
    return "";
}

// One of each floor that has some
void add_pots(Bodies& to, const Body& pot) {
    constexpr int kFloors[] = {1, 2, 3, 5, 6, 8, 9};
    for (const int floor : kFloors) {
        Body body = pot;
        body.state = "on floor " + std::to_string(floor);
        body.drawing.kind = GameDrawing::kPots;
        body.drawing.frame = floor;
        body.build = [floor](bool fine, Built& built) {
            SolidPlace place;
            place.y = place.rows = 16;
            add_pot(place, PotForm::of(floor, 8, 8), fine, built.shape);
            for (std::vector<Corner>* const corners : {&built.shape.seen, &built.shape.behind}) {
                for (Corner& corner : *corners) {
                    if (corner.u < Props::kOnCanvas / 2) continue;  // the dark at its foot
                    corner.u = static_cast<float>((corner.u - Props::kOnCanvas) * PotPaint::kUnit);
                    corner.v = static_cast<float>(corner.v * PotPaint::kUnit);
                }
            }
        };
        to.push_back(std::move(body));
    }
}

void add_form(Bodies& to, const Form& form) {
    if (form.shape == ThingShape::kNone && !form.count_parts()) return;  // the bodies of chests are in their own table
    Body body;
    const char* const sprite = sprite_of(form);
    body.key = std::string("thing ") + form.object + (*sprite ? " " : "") + sprite + " frame " + std::to_string(form.frame);
    body.object = form.object;
    body.drawing.kind = *sprite ? GameDrawing::kSprite : GameDrawing::kObject;
    body.drawing.name = *sprite ? sprite : form.object;
    body.drawing.frame = form.frame < 0 ? 0 : form.frame;
    body.drawing.wide = form.width;
    body.drawing.tall = form.height;
    if (form.parts[0].matter == Matter::kLeaves) return add_bushes(to, body, form);
    if (form.shape == ThingShape::kPot) return add_pots(to, body);
    body.build = built_as(form);
    // Parts of a machine lie on that. The board behind the bell is as wide as its tower, so what the game has drawn there is the picture of both.
    const bool is_bell = form.shape == ThingShape::kTowerBell;
    if (is_bell || form.shape == ThingShape::kTowerPuck || form.shape == ThingShape::kCuccoWing) body.place = Body::kRests;
    if (is_bell) {
        const Form& tower = *std::find_if(std::begin(kFormTable), std::end(kFormTable), [](const Form& other) { return other.shape == ThingShape::kBellTower; });
        body.drawing.name = sprite_of(tower);
        body.drawing.x = (form.width - tower.width) / 2.0;
        body.drawing.y = form.height - tower.height;
        body.drawing.wide = tower.width;
        body.drawing.tall = tower.height;
    }
    to.push_back(std::move(body));
}

// At the end of October they stand in the place of all pots.
void add_pumpkins(Bodies& to, const Form& pot) {
    constexpr const char* kFaces[kPumpkins] = {"with a grin", "up to something", "surprised", "just woken up"};
    for (int which = 0; which < kPumpkins; which++) {
        Body body;
        body.key = "pumpkin";
        body.state = kFaces[which];
        body.object = pot.object;
        body.drawing.kind = GameDrawing::kObject;
        body.drawing.name = pot.object;
        body.drawing.wide = pot.width;
        body.drawing.tall = pot.height;
        body.build = [which, rows = pot.rows()](bool fine, Built& built) {
            SolidPlace place;
            place.y = place.rows = rows;
            add_pumpkin(which, place, fine, built.shape);
        };
        to.push_back(std::move(body));
    }
}

void add_made(Bodies& to, const char* key, const char* object, const std::string& state, const Form& form, const char* sprite, int frame = 0) {
    Body body;
    body.key = key;
    body.object = object;
    body.state = state;
    body.drawing.kind = GameDrawing::kSprite;
    body.drawing.name = sprite;
    body.drawing.frame = frame;
    body.drawing.wide = form.width;
    body.drawing.tall = form.height;
    body.build = built_as(form);
    to.push_back(std::move(body));
}

void add_chests(Bodies& to) {
    constexpr std::pair<const char*, double> kLids[] = {{"", 0}, {"opening", 0.5}, {"open", 1}};
    for (int kind = 0; kind < kChestKinds; kind++) {
        for (const auto& [state, open] : kLids) {
            Body body;
            body.key = std::string("chest ") + kChestTable[kind].sprite;
            body.state = state;
            body.drawing.kind = GameDrawing::kPainted;
            body.drawing.name = kChestTable[kind].sprite;
            body.drawing.frame = open > 0.9;
            body.build = [kind, much = open](bool fine, Built& built) { add_chest(kChestTable[kind], much, built.shape, fine); };
            to.push_back(std::move(body));
        }
    }
}

}  // namespace

void add_things(Bodies& to) {
    for (const Form& form : kFormTable) {
        add_form(to, form);
        if (form.shape == ThingShape::kPot) add_pumpkins(to, form);
    }
    add_chests(to);
    // What the view cuts from larger pictures or puts together itself
    constexpr int kDeep = 9;  // of one that takes two tiles
    constexpr std::pair<const char*, int> kRings[] = {{"", 4}, {"sinking", 2}, {"sunk", 1}};  // and which of its pictures that is, of which the last one is up
    constexpr int kSteps = SwitchWall::kSteps / static_cast<int>(SwitchWall::Rising::kUp);
    for (const auto& [state, picture] : kRings) add_made(to, "ring", "oSwitchBlock", state, form_of_ring(16, kDeep, true, true, picture * kSteps), "sSwitchBlock", picture);
    add_made(to, "ring", "oSwitchBlock", "a long side", form_of_ring(48, kDeep, true, true, SwitchWall::kSteps), "sSwitchBlock", 4);
    add_made(to, "roller", "oEnemy_RollingSpike", "across", form_of_roller(64, 12, 0, 0), "sEnemy_RollingSpikes_V");
    add_made(to, "roller", "oEnemy_RollingSpike", "along", form_of_roller(12, 64, 0, 0), "sEnemy_RollingSpikes_H");
    for (const bool across : {true, false}) {
        for (const int load : {0, 1, 2, 5, MineCart::kLoads - 1}) {
            MineCart cart;
            cart.load = load;
            add_made(to, "cart", "oMineCart", std::string(across ? "across" : "along") + (load ? ", load " + std::to_string(load) : ""), form_of_cart(across, cart), across ? "sMineCart_Right" : "sMineCart_Down");
        }
    }
    add_made(to, "eye", "oEnemy_Beamos", "", form_of_eye(45), "sEnemy_Beamos_Eye", 9);
    to.back().place = Body::kRests;
    add_made(to, "gate post", "oFinalBossGate", "", form_of_gate_post(), "sFinalBossGate_Pole");
    constexpr const char* kRods[] = {"of stone", "of ice", "of fire", "of bombs", "of hearts", "of wealth"};  // as the game counts them
    for (int which = 0; which < static_cast<int>(std::size(kRods)); which++) {
        add_made(to, "rod", "oRodCharger", kRods[which], form_of_rod(which), "sItem_Rod", which);
        to.back().place = Body::kRests;
    }
}

}  // namespace beyond
