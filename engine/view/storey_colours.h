// The colours of what rises over the walls of a hall (upper_storey.h) for the lighter qualities. There its pixels work nothing out and look nothing up (storey_shaders.h), so each
// corner brings along what a better quality finds in the paint box, where the place of that was. The game goes on meanwhile, so whoever builds a room does a part at a time.
#pragma once

#include <vector>

#include "draw/graphics.h"

namespace beyond {

struct StoreyColour {
    double red = 0, green = 0, blue = 0;  // 1 as the paint box has it at the most, and up to 2 on the wall's own stone, which is lighter where it looks up (own_paint)
    double lit = 0;                       // how much of the light it gets that something beside it glows with, from 0 to 1 (StoreyMason::lit)

    static bool is_known(const Corner& corner);    // It has one colour, from the paint box. All of a storey has
    static bool runs(const Corner& corner);        // but the water that runs down there, whose corners keep their place on its way (CellarWater)
    static StoreyColour of(const Corner& corner);  // as the body shader would show it
    void tell(Corner& corner) const;               // instead of that place
    static StoreyColour told_by(const Corner& corner);
};

// Of as many corners from this one on. True: there is water among them.
bool tell_colours(std::vector<Corner>& corners, size_t from, size_t count);

}  // namespace beyond
