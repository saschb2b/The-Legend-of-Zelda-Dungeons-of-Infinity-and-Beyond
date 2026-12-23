// Things that are solid like the furniture: pots, chests, blocks. Everything else that the game draws stands like a card.
#pragma once

#include <cstdint>

#include "view/solids.h"

namespace beyond {

struct Form {
    static constexpr int kParts = 3;
    static constexpr int kAside = 16;  // so much wider is a picture with a price on both sides
    const char* object = "";          // and all that descend from it, with a sprite of this size
    uint8_t width = 0, height = 0;
    uint8_t flags = 0;                // BodyFlag
    Solid parts[kParts] = {};
    uint8_t below = 0;                // rows of its picture that lie on the floor in front of it

    int count_parts() const;
    int rows() const;                 // of its picture down to where it touches the floor
};

constexpr int kForms = 22;
extern const Form kFormTable[kForms];

// The same with what it costs, which the game writes below it.
Form form_with_price(const Form& form);
// A piece of a ring of blocks that rise out of the floor and sink into it again: `deep` rows from its frame's first or last edge on.
Form form_of_ring(int wide, int deep, bool first, bool last, int raised);
// A roller with spikes, as large as the way that it blocks.
Form form_of_roller(int wide, int deep);

}  // namespace beyond
