// The catalogue of all bodies that the view builds (tools/bodies.py makes a page of it): each of them alone, in all of its states, and from the same tables
// and functions as in the game. Nothing here is part of the game.
//
// Plain data in and out, so the small tests can go through all of them (tests/catalogue_bodies.cpp).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "view/flora.h"
#include "view/shape_maker.h"
#include "view/solids.h"
#include "view/vector.h"

namespace beyond {

// What the builders have made: four corners for each face, first those that the camera of the game sees. The others only throw a shadow there.
struct Built {
    std::vector<Corner> seen, behind;
    std::vector<Corner> plants;  // corners of plants.h, which go around their faces
    std::vector<SolidFaces::Foot> feet;
    // What it stands on, or the wall that it hangs on: a place there, and the ways that its drawing goes.
    struct Ground {
        Vector at, across{1, 0, 0}, along{0, 1, 0};
        Vector up{0, 0, 1};  // the way up of a wall that it stands in or before
    };
    Ground ground;

    // Some builders have lists of their own. gather() brings everything together.
    // Of plants in an area with colours of its own (flora.h)
    const Flora* flora = nullptr;
    SolidFaces solid;
    ShapeFaces shape;
    void gather();
    size_t faces() const { return (seen.size() + behind.size() + plants.size() + solid.corners.size() + shape.seen.size() + shape.behind.size()) / 4; }
};

// Where the game has its own drawing of it. Its upper left corner is so far from the place of the ground above.
struct GameDrawing {
    enum Kind : uint8_t {
        kNone,
        kTiles,    // of the sheet
        kSprite,   // `name` is that of the sprite,
        kObject,   // or of the object that has it
        kPainted,  // by this view, for all chests,
        kPots,     // or for the pots of the floor `frame`, whose drawing that of the object is
    };
    Kind kind = kNone;
    int wide = 0, tall = 0;  // pixels
    double x = 0, y = 0;
    std::vector<int> tiles;  // row by row,
    std::vector<int> over;   // and those of a second layer, or none
    std::string name;
    int frame = 0;
    int stones = -1;         // of this kind of walls: those on their tops (wall_stones.h) lie below the drawing in what the corners show,
    int ceiling = 0;         // or this tile again and again, where the view has not painted any,
    int beam = 0;            // and among them the timber that the walls of a house have, whose picture begins at this tile. 0: none
};

struct Body {
    // How the tables of the view know it: "piece 116,4" begins there on the sheet, "thing oPot frame 0" is an object and its frame.
    std::string key;
    std::string name;   // where one meets it and what it is, which never changes: "castle/blue-throne"
    std::string state;  // if it has several: "open", "in winter"
    std::string object;  // of the game, that looks so
    GameDrawing drawing;
    std::vector<GameDrawing> also;  // more drawings of the game that show it, like those on other walls
    enum Place : uint8_t {
        kStands,       // on the floor,
        kOnFurniture,  // on furniture,
        kHangs,        // on a wall,
        kRests,        // on other bodies beside it,
        kEncloses,     // around a room,
        kLeans,        // on the floor against a wall, so nobody gets behind it
    };
    Place place = kStands;
    double front = 0;  // of what leans: to which side it looks (Sight::around)
    std::function<void(bool fine, Built& to)> build;                  // gather() comes after that
};
// Builds it with all that an eye sees that goes around it (view/all_around.h). body.build() alone leaves out what nobody sees from the south. Of what encloses
// a room both are the same here: from outside one would only see the back of its walls.
void build_whole(const Body& body, bool fine, Built& to);

// All of them. Those with the same key follow each other.
std::vector<Body> all_bodies();
// The name that belongs to a key. Empty if it has none yet.
std::string name_of(const std::string& key);
// The areas by the number of their walls (carvings.h), and at last the last floor
const char* area_of(int kind);

}  // namespace beyond
