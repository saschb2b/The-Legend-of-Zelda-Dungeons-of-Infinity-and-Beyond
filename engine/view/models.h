// What stands and hangs in dungeons, built from shapes (modeller.h). Every kind of floor has its own: models_*.cpp.
//
// Plain functions and data, so they can be tested by themselves.
#pragma once

#include "view/modeller.h"
#include "view/wall_frame.h"

namespace beyond {

using Model = void (*)(Modeller&);

// That of the piece of furniture whose picture begins at this tile of the sheet, 4 by 4 tiles large. nullptr: it has no model of its own.
Model find_piece_model(int column, int row);
// That of a wall's decoration, in the order of carvings.h.
Model find_mural_model(int kind, int style);

// `u` and `v` are the place of the upper left corner of its picture.
ModelSpace space_on_floor(double x, double y, double z, double u, double v);
ModelSpace space_on_wall(const WallFrame& frame);

// Those of one kind of floor, in the order of the sheet.
struct FloorModels {
    Model pieces[4];
    Model murals[2];
};
extern const FloorModels kCastleModels;

}  // namespace beyond
