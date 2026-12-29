// What the scripts say about the pictures of several heroes who share one screen (NovaPartySight.gml), for whoever draws them (app/split.h).
#pragma once

#include <array>
#include <optional>
#include <vector>

#include "library/window_parts.h"
#include "system/seats.h"
#include "system/touch_controls.h"
#include "view/stage.h"

namespace beyond {

struct Sight {
    struct Look {                // of one hero
        double x = 0, y = 0;     // so far beside his own camera the eye is
        double end_x = 0, end_y = 0;  // and beside the end of that one's way, while he goes from one room to the next
        int quiet = -1;          // the group of sounds of which nobody here hears what his moment starts, because he is somewhere else. -1: none
    };
    WindowParts parts;           // of the window, with a picture in each of them
    int only = -1;               // whose picture is the only one here, because each of them has a device of his own. -1: they share this one
    std::array<Look, Seats::kMost> looks;
    std::vector<Shine> shines;   // lights in the rooms, for all of them
    std::optional<TouchControls::Part> whole;  // all of the window, while scripts draw in a part of it (beyond_party_draw_in)
};

}  // namespace beyond
