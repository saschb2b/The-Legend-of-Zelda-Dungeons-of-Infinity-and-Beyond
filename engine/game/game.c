#include "game.h"

#include "hd2d.h"

void game_open(Engine *e) { hd2d_open(e); }
void game_close(Engine *e) { hd2d_close(e); }
void game_frame(Engine *e) { hd2d_frame(e); }
void game_layer_begin(Engine *e, int layer) { hd2d_layer_begin(e, layer); }
void game_layer_end(Engine *e, int layer) { hd2d_layer_end(e, layer); }
bool game_draws(Engine *e, const Thing *thing) { return hd2d_draws(e, thing); }
bool game_picks_tiles(Engine *e, int layer) { return hd2d_picks_tiles(e, layer); }
uint32_t game_tile(Engine *e, int layer, int x, int y, uint32_t tile) { return hd2d_tile(e, layer, x, y, tile); }
