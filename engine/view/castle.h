// The castle of the title's place: a gate between two towers, a long wall, four round towers and more roofs behind them. It stands in its
// moat, on the lower floor.
#pragma once

#include <vector>

#include "view/prop_builder.h"

namespace beyond {

struct Castle {
    static constexpr double kMiddle = 352;               // the column of its gate
    static constexpr double kFront = 48, kBack = 34;     // the rows of its wall
    static constexpr double kBank = 116;                 // where the moat ends in the south
    static constexpr double kGateDoor = 56;              // the row of the gate itself
};

// What of it catches the rain.
struct CastleTower {
    double x, y, radius;
    double crown;           // the radius of its battlements
    double top;             // how high they are,
    double roof_radius;     // and the roof over it. 0: there is none, and one can stand on top
    double eaves, tip;
};
std::vector<CastleTower> castle_towers();

// `row` is the one of the group that everything of it belongs to.
void add_castle(PropBuilder& builder, int group, int row);

// The torches on its walls: where they burn. The large ones hang beside the gate.
struct Torch {
    double x, y, z;
    bool large;
};
std::vector<Torch> castle_torches();

// Its lit windows, for the light that they throw into the air.
struct LitWindow {
    double x, y, z;
};
std::vector<LitWindow> castle_windows();

}  // namespace beyond
