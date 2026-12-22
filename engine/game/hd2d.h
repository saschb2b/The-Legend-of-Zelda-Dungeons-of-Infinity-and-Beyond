// HD-2D view: the room becomes a raised model under a tilted camera and its sprites stand upright.
#pragma once

#include "engine.h"

void hd2d_open(Engine *e);
void hd2d_close(Engine *e);
void hd2d_frame(Engine *e);
void hd2d_layer_begin(Engine *e, int layer);
void hd2d_layer_end(Engine *e, int layer);
bool hd2d_draws(Engine *e, const Thing *thing);
bool hd2d_picks_tiles(Engine *e, int layer);
uint32_t hd2d_tile(Engine *e, int layer, int x, int y, uint32_t tile);
