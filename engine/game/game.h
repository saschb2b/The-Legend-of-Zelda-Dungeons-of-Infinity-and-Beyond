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
bool game_draws(Engine *e, const Thing *thing);  // true: this code draws the thing, the engine does not

#ifdef __cplusplus
}
#endif
