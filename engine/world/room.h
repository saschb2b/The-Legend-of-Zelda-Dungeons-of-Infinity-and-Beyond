// The room that is open: its size and its views. What lies in it is in world/layers.h and world/world.h.
#pragma once

#include <cstdint>

namespace beyond {

// A view shows what its camera sees in a part of the application surface, its port.
struct View {
    bool visible = false;
    int port_x = 0, port_y = 0, port_width = 0, port_height = 0;
    int camera = -1;                 // number in Cameras, -1 for none
};

struct Room {
    static constexpr int kViews = 8;

    int number = -1;                 // in Game::rooms, -1 before the first one is open
    int width = 0, height = 0;
    uint32_t background = 0;         // 0xBBGGRR. The layers of the kind Background say what is seen, this is only behind them
    bool draw_background = false;
    bool views_enabled = false;      // view_enabled. Without views the whole room fills the window
    View views[kViews];
    int current_view = 0;            // view_current: the one that is being drawn. Whoever draws sets it
    bool drawn = false;              // whether there was a picture of it already. Whoever draws sets it
};

}  // namespace beyond
