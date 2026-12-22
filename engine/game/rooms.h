// The rooms on screen as raised models, built from the game's own level data.
#pragma once

#include "engine.h"
#include "props.h"
#include "relief.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Room {
    int index, floor;  // the game's numbers for them
    double left, top, right, bottom;
    int tile_x, tile_y;  // of the room on the floor's tile maps
    uint8_t *cells;      // what the relief was built from
    Relief *relief;
    Props *props;
    int relief_mesh, prop_mesh;
} Room;

void rooms_open(Engine *e);
void rooms_close(Engine *e);
// Before a picture: the current room and the one being entered, rebuilt if their tiles changed.
void rooms_update(Engine *e);
int rooms_list(const Room **rooms);
const Room *rooms_current(Engine *e);  // or NULL
double rooms_height(double x, double y, bool lower);
bool rooms_spot(double x, double y, bool lower, Spot *spot);

// The tile layers that hold props, from the back to the front. The last ones are over the player.
enum { PROP_LAYERS = 10, FIRST_OVERHEAD = 8 };
int rooms_layer(int number);                     // the engine's layer
bool rooms_prop_tile(int number, int x, int y);  // is this tile of the map part of a prop?
// What to show in place of such a tile: the floor beside it if it is on a floor layer, else 0 for nothing.
uint32_t rooms_bare_tile(Engine *e, int number, int x, int y);

#ifdef __cplusplus
}
#endif
