// Fires in the houses. The game has drawn some without lighting them: the hearth with its kettle, the stove, the hot plate of a kitchen, a forge and
// the candle on a table. In this view they burn and light the room, for light has an origin that one sees (sunlight.h). So do iron that is still
// hot, and lava. In the village somebody is at home behind every window.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/burning.h"
#include "view/lamps.h"
#include "view/props.h"
#include "view/room_cells.h"

namespace beyond {

struct RoomFire {
    // The numbers that the shader knows them by (ember_shaders.h). The last six have no drawing.
    enum Kind : uint8_t { kHearth, kStove, kPlate, kForge, kCandle, kIron, kLava, kPane, kStall, kLitPane, kLantern, kKinds };
    // Of its drawing: half as wide and half as high as it is, in pixels of the game, and how it lies.
    struct Shape {
        enum Lies : uint8_t { kInFront, kLevel, kUpright };  // in the front of its piece, on its top, or facing the camera there
        float half, tall;
        Lies lies;
    };

    Kind kind = kHearth;
    bool lower = false;          // on the lower floor
    double x = 0, y = 0, z = 0;  // the middle of its drawing in the room, and of the foot of what stands
    double order = 0;            // the row of its piece of furniture, which is drawn before it
    double sleeps = 0;           // who has lit that window (House::sleeps), and which lamp of theirs burns in a lantern

    const Shape& shape() const;
    // What of it the clock moves (burning.h), or Burning::kKinds if it only glows, and its own number for that
    Burning::Kind burns() const;
    bool is_window() const { return kind == kPane || kind == kLitPane; }
    int own() const { return is_window() || kind == kLantern ? Burning::own_of_home(Burning::home_of(sleeps)) : Burning::own_at(x, y); }
    // What it throws into the room at such a moment, and how much that counts among other lamps.
    Lamp lamp(const Burning::Moment& now = {}) const;
    float weight() const { return kind == kPane || kind == kStall ? 1 : kind == kLava || kind == kLitPane ? 2 : 4; }
};

// `props` has to be built already.
std::vector<RoomFire> find_fires(const Props& props);
// Lava lights the rock around it, from a few places that stay where they are.
void light_by_lava(const Rectangle& lava, std::vector<RoomFire>& fires);
// In the evening the windows of the houses light what grows and lies before them, and most of all on the last one of the year.
void light_by_windows(const Props& props, std::vector<RoomFire>& fires);
// Whoever sells something from a rug is seen at first sight, also in a corner that no lamp reaches, for a little more light lies there. It is weak and
// wide, because nobody sees where it comes from. In a dark room there is none (Lighting::add_fires), and the game has set two braziers on the rug.
void light_stalls(const std::vector<Rectangle>& rugs, const CellGrid& grid, std::vector<RoomFire>& fires);

}  // namespace beyond
