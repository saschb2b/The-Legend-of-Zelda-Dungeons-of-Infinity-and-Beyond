// At the end of October pumpkins stand where pots stand on every other day (NovaSeasons_On): as large as those, with a face that somebody has carved into each, and a candle inside. Four of
// them differ in their form, their colour and their face, and a pot is always the same one. The light in them shines in a dark room, too, but it only shows itself: what the game hides
// there stays hidden.
#pragma once

#include "view/modeller.h"
#include "view/shape_maker.h"
#include "view/thing_shapes.h"

namespace beyond {

constexpr int kPumpkins = 4;  // kinds of them

// In the place of a pot. In the air (SolidPlace::eye) it does not light the ground.
void add_pumpkin(int which, const SolidPlace& place, bool fine, ShapeFaces& to);
// The same body anywhere: its middle is at 0 and its foot at the height of 0, `turned` a little to the left below 0. If it `glows`, the light of the candle comes through its skin.
void build_pumpkin(Modeller& to, int which, double turned, bool glows = true);
// Its light around its face and on the ground at that height, if one is part of another body
void add_candle_light(std::vector<Corner>& corners, double floor);

}  // namespace beyond
