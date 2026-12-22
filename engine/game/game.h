// Where the engine calls this game's own code.
#pragma once

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

void game_open(Engine *e);   // the game file is loaded and drawing is possible
void game_close(Engine *e);  // before the graphics go away
void game_frame(Engine *e);  // before each picture
// Around every layer of a view, from the back to the front.
void game_layer_begin(Engine *e, int layer);
void game_layer_end(Engine *e, int layer);
// Whether this code draws a thing itself. The engine then leaves it out.
bool game_draws(Engine *e, const Thing *thing);
// Whether it changes the tiles of a layer, and what the engine shows in place of each of them. 0: nothing.
bool game_picks_tiles(Engine *e, int layer);
uint32_t game_tile(Engine *e, int layer, int x, int y, uint32_t tile);

#ifdef __cplusplus
}
#endif
