// Whole pieces of furniture and of scenery (pieces.h), and what stands on them.
#include <string>
#include <utility>

#include "catalogue/gather.h"
#include "draw/tiles.h"
#include "view/furniture.h"
#include "view/meals.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/snow_caps.h"
#include "view/thing_shapes.h"
#include "view/village_models.h"

namespace beyond {

namespace {

constexpr double kAside = 0.45;  // of the light in a dark corner (PropBuilder::place_model)
constexpr int kSeed = 1234;

SolidPlace place_of(int rows) {
    SolidPlace place;
    place.y = rows;
    place.rows = rows;
    return place;
}

// Whose meal it is
std::string place_of(const Meal& meal) { return "in " + std::to_string(meal.floor) + ":" + std::to_string(meal.room) + (meal.when == Mealtime::kAlways ? "" : " in the morning"); }

void add_village(Bodies& to, const Body& like, const VillageBody& body) {
    const auto add = [&](std::string state, VillageModel model, bool snows) {
        Body one = like;
        one.state = std::move(state);
        one.build = [&body, model, snows](bool fine, Built& built) {
            Modeller modeller(space_on_floor(0, 0, 0, 0, 0), fine, built.seen);
            if (body.around) body.around(modeller, kSeed);
            model(modeller, kSeed);
            if (snows && !body.snowed) cover_with_snow(built.seen, {});
            if (body.wide > 0) built.feet.push_back({body.x, body.y, 0, body.wide, body.deep, body.round});
        };
        to.push_back(std::move(one));
    };
    add("", body.model, false);
    // Only what stands under the open sky has snow on it.
    if (find_stone_body(body.column, body.row) || find_square_body(body.column, body.row) || find_wooden_body(body.column, body.row)) add("in winter", body.snowed ? body.snowed : body.frozen ? body.frozen : body.model, true);
    if (body.carved) add("at the end of October", body.carved, false);
    for (const Meal& meal : all_meals()) {
        if (meal.model && meal.column == body.column && meal.row == body.row) add(place_of(meal), meal.model, false);
    }
}

void add_plants(Bodies& to, Body like, const Tree& tree) {
    like.drawing.y = -like.drawing.tall;  // It is built from its foot upwards.
    for (const bool snows : {false, true}) {
        like.state = snows ? "in winter" : "";
        like.build = [tree, snows](bool fine, Built& built) {
            Tree own = tree;
            own.snows = snows;
            Plant plant = fine ? grow_tree(own, 0) : grow_net(own, 0);
            built.plants = std::move(plant.foot);
            built.plants.insert(built.plants.end(), plant.crown.begin(), plant.crown.end());
        };
        to.push_back(like);
    }
}

// Some have their mirrored picture right beside them, and both are one body.
GameDrawing drawing_of_piece(const Piece& piece) {
    std::vector<int> tiles;
    const int wide = piece.width * (piece.doubled ? 2 : 1);
    for (int i = 0; i < wide * piece.height; i++) {
        const int column = i % wide, start = i / wide * piece.width;
        tiles.push_back(column < piece.width ? piece.tile(start + column) : piece.tile(start + wide - 1 - column) | static_cast<int>(kTileMirrored));
    }
    return drawing_of(std::move(tiles), wide);
}

}  // namespace

void add_furniture(Bodies& to) {
    for (const Piece& piece : kPieceTable) {
        Body body;
        body.key = at("piece", piece.left, piece.top);
        body.drawing = drawing_of_piece(piece);
        const int deep = piece.height * kTile;
        if (piece.under) body.place = Body::kRests;
        if (const Tree* const tree = find_tree(piece.left, piece.top)) {
            add_plants(to, std::move(body), *tree);
            continue;
        }
        if (const VillageBody* const village = find_village_body(piece.left, piece.top)) {
            add_village(to, body, *village);
            continue;
        }
        if (const Model model = find_piece_model(piece.left, piece.top)) {
            body.build = modelled(model, kAside);
        } else if (piece.shape != ThingShape::kNone) {
            body.build = [&piece, deep](bool fine, Built& built) { add_shape(piece.shape, place_of(deep), fine ? kFineShapes : kCoarseShapes, built.shape); };
        } else {
            body.build = [&piece, deep](bool, Built& built) { add_solids(piece.parts, piece.count_parts(), place_of(deep), built.solid); };
        }
        to.push_back(std::move(body));
    }
    for (const Upon& upon : kUponTable) {
        Body body;
        body.key = at("upon", upon.left, upon.top);
        body.drawing = drawing_of(upon.left, upon.top, upon.width, upon.height);
        body.place = Body::kOnFurniture;
        if (const VillageBody* const thing = find_table_thing(upon.left, upon.top)) {
            body.drawing.y = -upon.part.foot;  // Its foot is at 0, and its picture ends below that.
            body.build = modelled([thing](Modeller& modeller) { thing->model(modeller, kSeed); });
            for (const Meal& meal : all_meals()) {
                if (!meal.model || meal.column != upon.left || meal.row != upon.top) continue;
                Body one = body;
                one.state = place_of(meal);
                one.build = modelled([model = meal.model](Modeller& modeller) { model(modeller, kSeed); });
                to.push_back(std::move(one));
            }
        } else if (const Model model = find_upon_model(upon.left, upon.top)) {
            body.build = modelled(model, kAside);
        } else {
            body.build = [&upon](bool, Built& built) { add_solids(&upon.part, 1, place_of(upon.part.foot), built.solid); };
        }
        to.push_back(std::move(body));
    }
}

}  // namespace beyond
