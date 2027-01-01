// Makes texture pages of the pictures of the additions.
#pragma once

#include "core/png.h"
#include "data/game.h"

namespace beyond {

// Gives the picture of width x height pixels that lies at x, y in a sheet a page of its own, and returns its number in
// Game::texture_items. Unlike the pictures of the original it keeps its empty border. Where a pixel of the screen lies exactly between
// two pixels of a picture, rounding decides, and only with the same corners as in the recorded game it decides the same. This costs
// no drawing calls, because draw/ puts all pages together on one large texture.
int add_picture(Game& game, const Pixels& sheet, int x, int y, int width, int height);

// A frame from an original sheet, with its empty margins restored. Returns -1 if the rectangle does not fit.
int add_frame(Game& game, const Pixels& sheet, const Game::TextureItem& item);

// The same for pictures that stay together. The first one gives a page to a whole sheet and returns its number in Game::textures.
// draw/ makes a texture of its own of it. The second one returns the number of a picture on it.
int add_sheet(Game& game, Pixels sheet);
int add_part(Game& game, int page, int x, int y, int width, int height);

// The part of width x height pixels that lies at x, y in a sheet, with a border around it that repeats its outermost pixels.
Pixels with_border(const Pixels& sheet, int x, int y, int width, int height, int border_x, int border_y);

}  // namespace beyond
