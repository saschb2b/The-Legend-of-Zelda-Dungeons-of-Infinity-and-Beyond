// The raised model of a room: heights from its tiles, and the triangles that show them.
// Plain data in and out, so it can be tested without the engine.
#pragma once

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RELIEF_RIM 5     // tiles the model reaches past the room, so that no gap opens behind a raised edge
#define RELIEF_WALL 34   // height of an indoor wall in pixels
#define RELIEF_TREE 20   // and of trees
#define RELIEF_LOW -22   // the lower floor

enum {
    CELL_WALL = 1,   // rises from the upper floor
    CELL_ABOVE = 2,  // drawn over the player: roofs, treetops, door frames
    CELL_COVER = 4,  // the upper floor or anything on it
    CELL_UNDER = 8,  // rises from the lower floor
    CELL_ROOF = 16,  // a ceiling
    CELL_INNER = 32  // inside the room, not in the rim
};

typedef struct Stairs {
    int x, y, height;  // in pixels from the room's corner, always four tiles wide
    bool north;        // rises to the north
} Stairs;

typedef enum Pass { PASS_RIM, PASS_LOWER, PASS_UPPER, PASS_ROOF } Pass;

typedef struct Part {  // sixteen rows of tiles of one pass
    Pass pass;
    int first, count;
    double top, bottom;
} Part;

typedef struct Relief {
    int w, h;          // tiles, with the rim
    double x, y;       // where the model starts in the room
    bool indoors;      // some of it has a ceiling
    bool sky;          // nothing closes the room's top edge
    double *heights;   // of the upper floor at every corner of a tile
    double *depths;    // of the lower floor, NULL if the room has none
    Stairs *stairs;
    int stair_count;
    Part *parts;
    int part_count;
    Corner *corners;
    int corner_count;
} Relief;

// `cells` holds w * h tiles with the rim. The model starts at (x, y). In the forest the trees go on
// past every edge.
Relief *relief_build(const uint8_t *cells, int w, int h, double x, double y, bool forest,
                     const Stairs *stairs, int stair_count);
void relief_free(Relief *relief);
// Height of the floor at a point. Below the upper floor when `deep`, and on every stair.
double relief_height(const Relief *relief, double x, double y, bool deep);

#ifdef __cplusplus
}
#endif
