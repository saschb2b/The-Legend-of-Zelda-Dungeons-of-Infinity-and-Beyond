// Which rooms of the game are halls: rooms in which one stands, and does not look into from above. Their walls rise out of the picture (upper_storey.h), and
// what is around them is the dark and not the air.
//
// Every floor of the game has a line in a table (hall.cpp), and all that this line says is in one file of the floor's own (storey_castle.h). All others ask it and
// know nothing of floors. docs/VIEW.md, *A room one stands in*, says how a floor gets its own.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/ground.h"
#include "view/lamps.h"
#include "view/mood.h"
#include "view/storey_glow.h"
#include "view/storey_moment.h"
#include "view/upper_storey.h"
#include "view/windows.h"

namespace beyond {

class Planter;
class PropBuilder;
class ShaderSet;
struct Frame;
struct RoomModel;
struct RoomFire;
struct WallFeet;

struct Hall {
    using Build = void (*)(const StoreySite& site, std::vector<Corner>& to);  // nullptr: there is nothing of that
    using Open = void (*)(const StoreySite& site, RoomWindows& to);
    using Grow = void (*)(const StoreySite& site, Planter& to);
    // The part with this number, from 0 on, and whether there is another one. None may take long, because a picture waits for it: one wall, or a piece of one
    using BuildPart = bool (*)(const StoreySite& site, int part, std::vector<Corner>& to);
    BuildPart surround = nullptr;  // what the room is cut out of, as low as its walls in the south: that is drawn before all walls (wall_mass.h)
    Build close = nullptr;     // what one sees of its high walls where they end on that. nullptr: their own stones
    Build outside = nullptr;   // and the outer sides of those that stand beside it, before the walls. nullptr: their own stones, too (back_walls)
    Build bury = nullptr;      // and what lies over the ways out at both sides, in place of their tops of stone
    BuildPart raise = nullptr;     // what rises over the walls,
    bool closes = false;           // For an eye behind him it stands in the south, too (find_runs_around): a house has four walls.
    UpperStorey::Stand (*stands)(const StoreySite& site) = nullptr;  // where, if not on every run as it is. Without that each face belongs to the run that it is nearest to
    BuildPart before = nullptr;  // and what of that stands before whatever goes by up there (StoreyMoment::Habit::body), and has none of its light
    Build edges = nullptr;       // what goes down along the ends of its walls to the low ones in the south. nullptr: their pale ledge does (edge_walls)
    Build pours = nullptr;       // the water behind that: what falls there (storm_drain.h), or a lake behind glass (lake_panes.h). It has shaders of its own, so it
    using Draws = void (*)(Graphics& graphics, const ShaderSet& shaders, const Frame& frame, const RoomModel& room);
    Draws draws_water = nullptr;  // says who draws it
    Build frame = nullptr;     // what stands in the corners of the south, before the room and as dark as it says
    Grow grow = nullptr;       // Grass and leaves on all of that, in the layer that is drawn after it (Meadow::kOnWalls)
    bool is_broken = false;    // What rises ends before the picture does, and over it one sees what the room is cut out of, and then the dark.
    std::vector<UpperStorey::Opening> (*opens)(const StoreySite& site) = nullptr;  // where light falls through it. All of that is as `windows` says
    // More of those of `windows` than the room has: the storey has them because a wall needs some. One sees the same light in them, and it comes in softly (add_soft).
    std::vector<UpperStorey::Opening> (*shows)(const StoreySite& site) = nullptr;
    void (*at_feet)(PropBuilder& to, const WallFeet& feet) = nullptr;  // What stands on its floor at the feet of its walls (wall_feet.h)
    // What has happened to its floor, and where, in the same places as all of the site: water that comes in, soot below a fire, sand under a gap, dust, leaves,
    // rubble. The ground lays what comes of it (ground_age.h).
    void (*traces)(const StoreySite& site, std::vector<GroundTrace>& to) = nullptr;
    RoomWindow::Style windows = RoomWindow::kNone;  // what lets the light in. One that is tall goes through the storey (RoomWindow::is_tall). kNone: that of windows_on
    Open open = nullptr;       // An opening that is no window: a gap in that storey. A room of such a floor has only the windows that the game has drawn.
    double carries = 1;        // so many times as tall is a pilaster of the wall below, but always up to the crown. Above 1.21 its head comes over that, and a column can stand on it
    bool stands_free = false;  // Things stand in it beside and behind each other. So for an eye behind him its shades and its light come after all that is solid (UpperStorey::soft)
    double springs = 0;        // A fall comes out of what rises over its wall, so far behind the edge of that (falls.h). 0: it begins at the edge
    bool greets = true;        // whether the smoke with which a floor begins (Staging::greet) is in its dark rooms, too
    float flash = 0;           // so much of the lightning far away one sees (Night::far), if it does not fall in through tall windows
    std::vector<Lamp> (*lights)(const StoreySite& site) = nullptr;  // Two or three places of light that only what rises takes, and the more of it in that flash:
                               // daylight in an opening falls on the stones beside it. A dark room has none, unless something shines there by itself
    bool lights_each = false;  // Each of them shines on nothing but the wall it is nearest to. So every wall has room for as many as a picture has for all (Lamps::kMost)
    std::vector<UpperStorey::Seam> (*seams)(const StoreySite& site) = nullptr;
    void (*hang)(StoreySite& site, RoomFire& stall) = nullptr;  // where the light above a seller's rug hangs
    Colour back;               // the dark behind all that
    bool keeps_air = false;    // The room below has a light of its own that was made for it, and only the dark behind it changes (in)
    StoreyMoment::Habit moment;  // what goes by up there,
    StoreyGlow::Habit glow;      // and the light of what glows there: its colour on the stone beside it, and how it beats

    // That of a room, or nullptr for one that is none. `floor` is the game's number, 0 to 13.
    static const Hall* of(int floor, bool is_outdoors, bool is_house, bool is_arcade = false);
    Mood in(Mood mood) const;  // nobody looks past its walls into the air any more
};

// For something that is there so fast, in the largest room as well, that it needs no parts: hall.surround = at_once<lay_my_own>
template <Hall::Build build>
bool at_once(const StoreySite& site, int, std::vector<Corner>& to) {
    build(site, to);
    return false;
}

}  // namespace beyond
