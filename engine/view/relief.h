// The raised model of a room: heights from its tiles, and the faces that show them.
//
// The upper floor lies at height 0, its walls rise from it, and a lower floor lies below. A room with a ceiling has steep walls
// (walls.h), and everywhere else the ground slopes (slopes.h). Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/cells.h"
#include "view/ground_form.h"
#include "view/walls.h"

namespace beyond {

struct Relief {
    enum Pass {
        kLowerRim,
        kLower,
        kUpperRim,
        kUpper,
        kBetween,  // of a tall room: once more what the pictures of the upper floor have on the lower half of its walls
        kHigher,
        kRoof,
        kWays,     // over the ways to other rooms, as long as there is no other room
    };
    // What a pass draws one after the other: the walls below its floor, what lies as in the flat picture, and all that stands on it. Of a tall room what is
    // lower than the upper floor would be comes before the rest, in the light of the lower one.
    enum Layer { kUnder, kLevel, kFoot, kSteep };
    // The last two are the land around all of the village, and what of it lies over the edge of a room (uplands.h).
    enum Side { kNorth, kWest, kEast, kSouth, kSides, kAround = kSides, kOverEdge, kWaySides };
    // Some rows of tiles of one of these. All of a layer follow each other, from the back to the front.
    struct Part {
        Pass pass;
        Layer layer;
        uint32_t first, count;        // quads in `corners`
        float top, bottom;            // in the room
        Side side = kNorth;           // to which these ways lead
        // One face of a closed wall: which way it looks, and where it stands, as x or y. An eye behind it sees nothing of it.
        int across = 0, down = 0;
        float line = 0;
        bool above = false;           // dark upper storey of a wall standing in the room (fades once the eye looks over its crown)
        bool cap = false;             // finished stone top over an interior wall (drawn only while its dark upper storey is fading or gone)
        bool has_trodden = false;     // whether any quad carries Relief::kTrodden
        bool has_bricks = false;      // whether any quad can satisfy is_a_brick()
        bool has_hewn = false;        // whether any quad can satisfy is_hewn()
        bool has_plain = false;       // whether any quad has drawn.w > 1.5 (wall stones/courses)
        bool has_water_face = false;  // whether any quad can satisfy face.z > 0.93 && !plain
        bool has_blades = false;      // whether any quad carries Matter::kBlade
    };

    int width = 0, height = 0;        // tiles, with the rim
    float x = 0, y = 0;               // where the model starts in the room
    bool indoors = false;             // it has a ceiling
    bool sky = false;                 // nothing closes the room's top edge
    bool meadow = false;              // it lies under the open sky, and its walls are cliffs with grass on them
    bool tall = false;                // it has only the lower floor. Its walls rise from there
    bool closed = false;              // it has them on all sides, without tops, for an eye that goes around in it (closed_walls.h)
    int wall_kind = -1;               // of dungeon that its walls belong to (wall_styles.h)
    float goes_on = 0;                // From this row on its ground goes on beyond the room, in large pieces (Surroundings::add_land). 0: it does not
    std::vector<Stairs> stairs;
    std::vector<Part> parts;
    // Four for each quad. Red and green are x and y of the normal, blue is the light from above, alpha how much of all light is there.
    // u and v are the place of its picture in the room. wall_faces.h says what is added to u. To v kMatter is added as often as the number
    // of what the picture shows says.
    static constexpr float kMatter = 8192;
    // The edge of a way that people have trodden (GroundForm::Land) has this added to u, and kBeside as often as Edge::number says. There alpha says
    // how far it is from the edge: more than a half on grass, and a whole one so many pixels away.
    static constexpr float kBeside = 32768, kTrodden = 8 * kBeside, kEdge = 12.75f;
    std::vector<Corner> corners;
    std::vector<Corner> hidden;  // Faces of walls that no eye above sees, if they were asked for (ReliefBuilder::spare_hidden). Only the heights know of them.

    // Of a room with walls that stand straight:
    std::unique_ptr<const Walls> walls;
    std::unique_ptr<const Walls> below;  // those around its lower floor, if it has both
    std::unique_ptr<const Walls> own_walls, own_below;  // Of a room that is seen from all around: as the game's own view has them, until its windows have their places.
    GroundForm forms[2];                 // what lies on the lower floor and on the upper one
    // Of slopes:
    std::vector<float> heights;       // of the upper floor at every corner of a tile, row by row
    std::vector<float> depths;        // of the lower floor. Empty if the room has none

    // Height of the model at a point of the room. That of the lower floor if `deep`, and on every stair.
    double height_at(double at_x, double at_y, bool deep) const;
    // And how high sand or a carpet lies over that. Feet stand on it.
    double ground_at(double at_x, double at_y, bool deep) const;
    // How far everything that stands there rises over this floor.
    double rise_at(double at_x, double at_y, bool deep) const;
    // Where the model has what the flat picture shows on a wall of this floor. False if that is not on a wall.
    bool find_place(double at_x, double at_y, bool deep, Walls::Place& place) const;
    const Walls* walls_of(bool deep) const { return !deep || tall ? walls.get() : below.get(); }
};

Relief build_relief(const CellGrid& given, std::vector<Stairs> stairs, bool meadow);

}  // namespace beyond
