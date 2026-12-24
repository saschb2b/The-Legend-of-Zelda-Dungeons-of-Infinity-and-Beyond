// The track on which the dwarves push their carts: iron rails on sleepers of wood. The game's tiles say where it runs. Where there is no floor
// below it, beams and trestles carry it.
#pragma once

#include <vector>

#include "view/prop_builder.h"
#include "view/props.h"

namespace beyond {

// Which way a tile of a track goes. It is one half of its width.
struct Track {
    enum Kind { kNone, kAlong, kAcross, kBend } kind = kNone;  // from north to south, from west to east, or around a corner
    int column = 0, row = 0;                                   // of this tile in its piece
    bool east = false, south = false;                          // where a bend leads
};
Track track_of(int column, int row);  // of the sheet of tiles

// A straight piece, or a bend of two by two tiles.
struct TrackRun {
    Track::Kind kind = Track::kNone;
    int left = 0, top = 0, length = 0;  // all in tiles
    bool east = false, south = false;
    bool carried = false;               // no floor lies below it
};
std::vector<TrackRun> find_tracks(const Props& props, int plane);

// Builds all of that, and says in `props` which tiles are theirs.
void build_tracks(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
