// Scenery made of tiles: houses, trees, fences and furniture, which rise from the floor.
// Plain data in and out, so it can be tested without the engine.
#pragma once

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum Shape {
    SHAPE_NONE,   // painted flat on the floor or wall
    SHAPE_STAND,  // upright and facing the camera, like a sprite
    SHAPE_FRONT,  // the wall of a house or the front of a counter
    SHAPE_TOP,    // the level top above such a front
    SHAPE_ROOF,   // a top that slopes up from its edges
} Shape;

typedef struct Prop {
    uint8_t shape;
    uint8_t rows;  // of tiles down to its foot, with this one. For a top the height of its front
    uint8_t gap;   // empty pixels between the picture of what stands and the end of its last tile
} Prop;

typedef enum Use { USE_FLOOR = 1, USE_WALL = 2, USE_ABOVE = 4 } Use;  // the kind of layer a tile is on

// What a tile of the game's sheet shows. `data` is a tile as the map stores it. A front with 0 rows is
// as high as the tiles below it say.
Prop prop_of(uint32_t data, Use use);

// The tiles of a room lie on three planes: on the lower floor, on the upper one and over the player.
enum { PLANE_LOWER, PLANE_UPPER, PLANE_ABOVE, PLANES };

typedef struct PropCell {
    uint8_t shape, rows, gap;
    uint8_t first;  // the lowest tile layer that belongs to it. Those above it in this plane do too
    uint8_t cover;  // the upper floor is here
} PropCell;

// Props are drawn in these groups.
enum {
    GROUP_LOWER,  // on the lower floor
    GROUP_OVER,   // the same, but their upper parts reach in front of the upper floor
    GROUP_UPPER,  // on the upper floor
    GROUPS
};

// A corner's u and v are its place in the flat room. Its red is the light on it, its green tells
// whether the picture is overhead, its blue is the height over the foot of what stands.
typedef struct Props {
    int w, h;      // tiles
    double x, y;   // where they start in the room
    PropCell *cells;
    Corner *corners;
    int corner_count;
    int rows;                 // that faces are sorted by, from north to south
    int *starts[GROUPS + 1];  // the first corner of every row. One group ends where the next begins
} Props;

#define PROP_RISE 1.65  // height of a front for every pixel of its picture, as the camera looks down on it

// `cells` holds the three planes one after another, w * h tiles each.
Props *props_build(const PropCell *cells, int w, int h, double x, double y);
void props_free(Props *props);
// The corners of a group whose foot lies north of `to` but not of `from`, both in the room.
void props_between(const Props *props, int group, double from, double to, int *first, int *count);

typedef struct Spot {
    double y, z;   // on the floor and above it
    double foot;   // the row of the flat picture that touches it
    double order;  // things further south are in front
} Spot;

// Where something is that the game shows at (x, y), if a prop carries it. `lower` asks for the lower floor.
bool props_spot(const Props *props, double x, double y, bool lower, Spot *spot);

#ifdef __cplusplus
}
#endif
