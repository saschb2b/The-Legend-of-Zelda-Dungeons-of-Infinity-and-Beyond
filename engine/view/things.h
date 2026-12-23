// The game's things in the view: which of them it shows by itself, and where they stand.
#pragma once

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "draw/graphics.h"
#include "script/names.h"
#include "view/props.h"
#include "world/layers.h"

namespace beyond {

class RoomModels;
class World;

// The layers of objects from the lower floor up.
enum Level { kLevelLower, kLevelAboveLower, kLevelUpper, kLevelAboveUpper, kLevelHighest, kLevels };

struct ThingType {
    enum Kind : uint8_t {
        kStanding,
        kSky,      // far below everything
        kFloor,    // spread over the floor
        kPainted,  // part of the room's picture
        kFall,     // a waterfall: runs over the wall and stands in the lower floor's water
        kCover,    // covers the picture
        kSorter,   // the game's object that draws the sorted ones
    };
    Kind kind = kStanding;
    bool sorted = false;  // drawn by the game in the order of their position, not by their layer
    bool casts = false;   // a shadow
    bool placed = false;  // may hang on a house, lie on a table or sit on a stool, and moves with it
    bool shines = false;  // by itself, like flames and magic
    bool falls = false;   // rain and leaves, which nothing lights by itself
    bool lifted = false;  // the player can carry it
    bool held = false;    // the player always has it in his hand
    bool flies = false;   // from where it was shot to a wall
};

struct Stand {
    const ThingType* type = nullptr;
    int object = -1;
    double x = 0, y = 0;   // where the game has it
    int level = 0;
    Graphics::Recording drawing;  // what its Draw event drew
    static constexpr double kMostBelow = 12;  // what reaches further, like a roller with spikes, lies on the floor
    double below = 0;      // how far the figure reaches below spot.foot
    double middle = 0;     // the sprite's, in the room
    Spot spot;
    bool low = false;      // belongs to the lower floor
    bool raised = false;   // on scenery
    float casts = 0;       // how strong its shadow on the floor under it is
    Rectangle open;        // what the walls leave of it that it walks under, in the flat picture. Empty for everything else
    bool is_cut() const { return open.right > open.left; }
    // Wall lights and pieces of the floor belong to the picture that is draped over the room.
    bool is_painted() const { return type->kind == ThingType::kPainted && level < kLevelAboveUpper && !raised; }
};

// Goes through what stands on a level, which is in order, from the back to the front. Calls `thing` for each and before that `scenery` for
// the rows that lie further back.
template <typename Scenery, typename Thing>
void each_from_the_back(const std::vector<Stand>& stands, int level, Scenery&& scenery, Thing&& thing) {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    double done = -kInfinity;
    for (const Stand& stand : stands) {
        if (stand.level != level || stand.is_painted()) continue;
        // Scenery with its foot in the same row stands behind.
        const double until = std::floor(stand.spot.order + 4) + 1;
        if (until > done) {
            scenery(done, until);
            done = until;
        }
        thing(stand);
    }
    scenery(done, kInfinity);
}

class Things {
public:
    Things(World& world, const RoomModels& rooms);

    // Whether the game has what the view cannot do without.
    bool complete() const { return link_ >= 0 && camera_ >= 0; }
    int link() const { return link_; }      // the player's object
    int camera() const { return camera_; }
    int renderer() const { return renderer_; }  // which brings the room's picture to the window, or -1
    int intro() const { return intro_; }        // the night in front of the castle, or -1

    // Before a picture: looks up the layers of the present room.
    void begin();
    const ThingType& type_of(const Instance& instance) const { return types_[static_cast<size_t>(instance.object)]; }
    // An instance's sprite as it is drawn, with its origin from the upper left corner. All 0 without one.
    struct Size {
        double width = 0, height = 0, left = 0, top = 0;
    };
    Size size_of(const Instance& instance) const;
    // How high it is at a place. Walls and doorways, which rise, do not lift what flies: it hits them as high as it flew. Only those south
    // of the floor do.
    double height_of(const ThingType& type, double x, double y, bool low) const;
    // Finds out where a thing stands. False if it belongs into the flat picture.
    bool find_stand(Instance& instance, const Layer& layer, Stand& stand);

private:
    template <size_t kCount>
    void mark(const char* const (&names)[kCount], bool ThingType::*what);
    template <size_t kCount>
    void set_kind(const char* const (&names)[kCount], ThingType::Kind kind);
    int level_of(const Instance& instance, const Layer& layer) const;
    Instance* holder_of(Instance& instance) const;
    double drawn_below(const Instance& instance) const;
    int floor_of(Instance& instance, int level) const;
    double glide(int instance, double height);

    World& world_;
    const RoomModels& rooms_;
    const Name foot_, width_, height_, floor_, state_;  // of the game's own variables
    int link_ = -1, camera_ = -1, renderer_ = -1, intro_ = -1, fairy_queen_ = -1;
    std::vector<ThingType> types_;        // of every object
    const Layer* levels_[kLevels] = {};
    const Layer* floors_[2] = {};         // of what lies on the lower and the upper floor
    struct Flight {
        int instance;
        double height;
        bool seen;  // in this picture
    };
    std::vector<Flight> flights_;         // of what moves over both
};

}  // namespace beyond
