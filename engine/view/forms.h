// Things that are solid: pots, chests, blocks. Some are made of the same parts as the furniture, others have a shape of their own.
// Everything else that the game draws stands like a card.
#pragma once

#include <cstdint>

#include "view/mine_carts.h"
#include "view/solids.h"
#include "view/thing_shapes.h"

namespace beyond {

struct Form {
    static constexpr int kParts = 3;
    static constexpr int kAside = 16;  // so much wider is a picture with a price on both sides
    static constexpr int kTurns = 8;   // positions of a roller
    const char* object = "";          // and all that descend from it, with a sprite of this size
    uint8_t width = 0, height = 0;
    uint8_t flags = 0;                // BodyFlag
    Solid parts[kParts] = {};
    ThingShape shape = ThingShape::kNone;       // instead of them
    uint8_t foot = 0;                 // the row where that touches the floor
    int8_t frame = -1;                // the only frame of the sprite that looks like this. -1: all do
    uint8_t turned = 0;               // a roller: how far it has rolled, in parts of a quarter of a turn
    bool numbered = false;            // which frame that is stands in a variable of its own
    uint8_t aside = 0;                // where the picture of the thing itself begins in this one
    uint8_t below = 0;                // rows that lie on the floor in front of it
    bool mirrored = false;            // the game draws this one the other way round

    int count_parts() const;
    int rows() const;                 // of its picture down to where it touches the floor
};

constexpr int kForms = 73;
constexpr int kFlowersFrame = 1;  // of a bush
extern const Form kFormTable[kForms];

// The same with what it costs, which the game writes below it.
Form form_with_price(const Form& form);
// A piece of a ring of blocks that rise out of the floor and sink into it again (switch_walls.h): `deep` rows from its frame's first or last edge on.
Form form_of_ring(int wide, int deep, bool first, bool last, int raised);
// A roller with spikes, as large as the way that it blocks. It has rolled so far to the right or to the front, in pixels.
Form form_of_roller(int wide, int deep, double rolled, int frame);
// The cart of a mine, which looks like this (mine_carts.h).
Form form_of_cart(bool across, const MineCart& cart);
// The eye of a statue, which has gone around it by so many of its steps, a post of the last gate, and one of the game's rods in its ring (still_things.h).
Form form_of_eye(int step);
Form form_of_gate_post();
Form form_of_rod(int which);

}  // namespace beyond
