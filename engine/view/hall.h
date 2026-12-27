// Which rooms of the game are halls: rooms in which one stands, and does not look into from above. Their walls rise out of the picture (upper_storey.h), and
// what is around them is the dark and not the air.
//
// Every floor of the game has a line in a table (hall.cpp), and all that this line says is in one file of the floor's own (storey_castle.h). All others ask it and
// know nothing of floors. docs/VIEW.md, *A room one stands in*, says how a floor gets its own.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/mood.h"
#include "view/storey_moment.h"
#include "view/windows.h"

namespace beyond {

struct StoreySite;

struct Hall {
    using Build = void (*)(const StoreySite& site, std::vector<Corner>& to);  // nullptr: there is nothing of that
    // The part with this number, from 0 on, and whether there is another one. None may take long, because a picture waits for it: one wall, or a piece of one
    using BuildPart = bool (*)(const StoreySite& site, int part, std::vector<Corner>& to);
    Build surround = nullptr;  // what the room is cut out of, as low as its walls in the south: that is drawn before all walls (wall_mass.h)
    BuildPart raise = nullptr;  // what rises over the walls,
    Build before = nullptr;    // and what of that stands before whatever goes by up there (StoreyMoment::Habit::body)
    Build frame = nullptr;     // what stands in the corners of the south, before the room and as dark as it says
    RoomWindow::Style windows = RoomWindow::kNone;  // what lets the light in. One that is tall goes through the storey (RoomWindow::is_tall). kNone: that of windows_on
    double carries = 1;        // so many times as tall is a pilaster of the wall below. Above 1.2 its head comes over the crown, and a column can stand on it
    float flash = 0;           // so much of the lightning far away one sees (Night::far), if it does not fall in through tall windows
    Colour back;               // the dark behind all that
    StoreyMoment::Habit moment;  // and what goes by up there

    // That of a room, or nullptr for one that is none. `floor` is the game's number, 0 to 13.
    static const Hall* of(int floor, bool is_outdoors, bool is_house);
    Mood in(Mood mood) const;  // nobody looks past its walls into the air any more
};

}  // namespace beyond
