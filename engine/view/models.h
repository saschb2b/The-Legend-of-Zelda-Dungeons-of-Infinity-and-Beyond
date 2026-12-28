// What stands and hangs in dungeons, built from shapes (modeller.h). Every kind of floor has its own: models_*.cpp.
//
// Plain functions and data, so they can be tested by themselves.
#pragma once

#include "view/modeller.h"
#include "view/wall_frame.h"

namespace beyond {

using Model = void (*)(Modeller&);

// That of the piece of furniture whose picture begins at this tile of the sheet, 4 by 4 tiles large, or of a pillar. nullptr: it has no model
// of its own.
Model find_piece_model(int column, int row);
// Every kind of floor has a square pillar and something else that stands where one could stand, 2 by 4 tiles large.
Model find_pillar_model(int kind, bool is_other);
// The basin of the fairies and the two pedestals, which every kind of floor shares, by the first column of their picture in the first row of the sheet.
Model find_station_model(int column);
// From this height on such a piece is slender and leans out over what lies below it, as a statue with wings does: a lamp beside it shines past that. 0: it is in the way with all of it.
double slender_from(int column, int row);
// A block with a mask on it, beside the way of the last floor.
Model mask_block_model();
// That of a small thing on furniture (pieces.h), by the upper left tile of its picture. Where it lies its lowest row is 0 high.
Model find_upon_model(int column, int row);
// That of a wall's decoration, in the order of carvings.h.
Model find_mural_model(int kind, int style);

// The two that are eight tiles wide, on northern walls of the fortress.
Model find_great_mural_model(int style);

// `u` and `v` are the place of the upper left corner of its picture.
ModelSpace space_on_floor(double x, double y, double z, double u, double v);
ModelSpace space_on_wall(const WallFrame& frame);

// Those of one kind of floor, in the order of the sheet.
struct FloorModels {
    Model pieces[4];
    Model murals[2];
};
extern const FloorModels kCastleModels, kBasementModels, kPrisonModels, kCatacombsModels, kSewersModels, kLanmolaModels, kRuinsModels, kTempleModels, kMoldormModels, kFortressModels;

}  // namespace beyond
