// What the scripts say about the picture of several heroes who share one screen (NovaPartySight.gml), for whoever draws it (app/split.h).
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include "system/seats.h"
#include "view/fitting.h"
#include "view/stage.h"

namespace beyond {

// The picture of the game on its way from one place in its window to another. It keeps its pixels until it is there.
struct Slide {
    Placing from, to;
    double part = 0;  // of the way
    bool moves() const { return part > 0 && part < 1; }  // or it rests at one of its ends
    Placing now() const {
        const auto mix = [this](int a, int b) { return static_cast<int>(std::lround(a + (b - a) * part)); };
        return {to.window, mix(from.left, to.left), mix(from.top, to.top), {mix(from.shown.width, to.shown.width), mix(from.shown.height, to.shown.height)}};
    }
};

struct Sight {
    struct Look {
        double x = 0, y = 0;     // so far beside his own camera the eye is
        double end_x = 0, end_y = 0;  // and beside the end of that one's way, while he goes from one room to the next
        std::optional<Slide> way;  // of his picture, from the one for all to that in his own part of the window
    };
    int parts = 1;               // of the window, side by side: one for all, or one for each
    int lead = 0;                // the hero in whose moment the one for all is drawn
    int only = -1;               // whose picture is the only one here, because each of them has a device of his own. -1: they share this one
    int quiet = -1;              // the group of sounds of which nobody here hears what the other one's moment starts, because he is somewhere else. -1: none
    std::array<Look, Seats::kMost> looks;
    std::vector<Shine> shines;   // lights in the rooms, for all of them
};

}  // namespace beyond
