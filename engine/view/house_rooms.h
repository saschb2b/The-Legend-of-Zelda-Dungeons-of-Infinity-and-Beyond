// Who lives in the houses of the village, as far as their walls tell. No two rooms have the same, and nothing of it falls with dice: somebody has put it there.
#pragma once

#include <cstdint>

#include "view/house_stores.h"
#include "view/paint_box.h"
#include "view/wall_frame.h"

namespace beyond {

struct HouseRoom {
    // What is at a window: a cloth at its left (-1) or at its right (1), and a trough with herbs on its sill
    struct AtWindow {
        int8_t cloth = 0;
        bool herbs = false;
    };
    // What hangs on a wall (house_things.h)
    enum Kind : uint8_t {
        kNothing, kCloak, kSocks, kWeaving, kBoard,
        kApron, kLeatherApron, kBowls, kRope, kTackle, kNet, kCrutch, kSlate, kPointedHat, kMaps, kHorseshoes, kMugs, kRake,  // house_trades.h
        kFern, kScarves, kStaff, kShawl, kHoop, kGardenHat, kWreath, kTowel,                                                  // house_keepsakes.h
        kKinds
    };
    // Where one stands before it, in pixels of the room, and on which side the wall is: what counts along that wall is the middle of the thing.
    struct Thing {
        Kind kind = kNothing;
        WallFrame::Side side = WallFrame::kNorth;
        int16_t x = 0, y = 0;
    };
    // What hangs from the beams over a wall (house_stores.h): so many pixels from the left or the upper edge of the room. 0: nothing
    struct Store {
        HouseStores::Kind kind = HouseStores::kHerbs;
        WallFrame::Side side = WallFrame::kNorth;
        int16_t at = 0;
        bool between = false;  // on the wall between two halves of the house. One sees it only from in there
    };
    // What lies on the mantel of their hearth, before the hood (storey_house.cpp)
    enum OnMantel : uint8_t { kBare, kSpoon, kPots, kMug };
    // Where these people go every day: to their hearth, their table and their bed. Feet have worn a way from the door to each (ground_use.h).
    struct Goal { int16_t x = 0, y = 0; };
    static constexpr int kWindows = 4, kThings = 5, kStores = 7, kGoals = 4;

    int room = -1;
    PaintBox::Colour cloth = PaintBox::kLinen, stripe = PaintBox::kDarkRosy;  // of the cloths at its windows
    AtWindow windows[kWindows] = {};                                          // in the order of RoomWindows::all
    Thing things[kThings] = {};
    Store stores[kStores] = {};
    Goal goals[kGoals] = {};
    OnMantel mantel = kBare;
    float treads = 0.2f;  // How much their feet have worn the floor (GroundPlan::Goal). More of it makes the whole middle of a room lighter.
};

// `room` is its number in the village.
const HouseRoom& house_room(int room);

}  // namespace beyond
