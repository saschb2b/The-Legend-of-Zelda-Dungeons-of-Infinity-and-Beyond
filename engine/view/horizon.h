// What lies around the rooms under the open sky, for an eye that goes around the player (camera.h): the sky, the land that goes on behind the cliffs of the
// village, with hills and woods on it, and the forest in front of the castle, which rises in the north of that.
//
// The sky follows the same hour, season and shower as the village (sky_weather.h). The forest has its own storm, lit from inside by the game's lightning.
//
// The land begins at the edge of the rooms, as high as these end there, so it lies on their rims (kRim), which nobody sees otherwise. Its
// trees have the shapes of the title's forest (grove_looks.h), painted once as one sees them from the side. They are cards that always turn to the eye,
// and those that stand furthest from the rooms are drawn first: whoever is between the rooms sees each before all that stand behind it.
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "draw/drawing.h"
#include "draw/graphics.h"
#include "view/cloud_banks.h"
#include "view/grove_looks.h"
#include "view/heights.h"
#include "view/look.h"
#include "view/plants.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/sky_stars.h"
#include "view/wood_maker.h"

namespace beyond {

class Horizon {
public:
    // `castle` is the number of the picture with all of its parts (heights.h).
    Horizon(Drawing& drawing, const ShaderSet& shaders, int castle)
        : graphics_(drawing.graphics), shaders_(shaders), castle_(drawing, shaders, castle) {}
    void close();
    // The top of the last tower looks down on the very banks that stand over the village.
    CloudBanks& clouds() { return clouds_; }
    void add_shaders();  // for the first picture of it, or a test
    std::vector<int> shaders(Quality quality);  // all that it needs there

    // Whether the player is where one sees it.
    static bool is_there(const RoomModels& rooms);
    // One step of what it needs only once: the pictures of the trees, and the castle behind the forest. Whether there was one left on a floor with such a place.
    // A picture of it does all the rest.
    bool prepare(const RoomModels& rooms) { return is_near(rooms) && make_next(rooms); }
    // The air before everything that is far away there: its light, where it begins, 1 / the way after which two thirds of it are there, and how much of it there is
    // at most.
    struct Air {
        Colour light;
        float begins = 0, thicker = 0, most = 0;
    };
    static Air air(const Lighting& lighting, const RoomModels& rooms, const TiltedCamera& camera);
    // On a canvas with depths, after what hides much of it. The matrices are those for what lies flat over the whole picture.
    void draw(const Frame& frame, const RoomModels& rooms);

private:
    struct Room {
        double left, top, right, bottom;
        bool operator==(const Room& other) const { return left == other.left && top == other.top && right == other.right && bottom == other.bottom; }
        double away(double x, double y) const;
    };
    struct Tree {
        double x = 0, y = 0, size = 1, tone = 0, own = 0, away = 0;
        int look = 0, kind = 0;
    };
    struct Look {                   // of a place at this time: what is near the horizon, and what is high above it
        Colour low, high, sun;
        Colour grass, meadow, wood;
        float near;                 // how much lighter the grass is beside the rooms
        float leaves[4][4];
        float wind;
        float others = 0;           // so many of the trees that have the first two of these colours have one of the other two instead
        // At another hour than noon:
        float glows = 1;            // how much of the light around the sun is still there
    };
    static bool is_forest(const RoomModels& rooms) { return rooms.floor() == 0; }
    static bool is_near(const RoomModels& rooms);
    static Look look_of(const Lighting& lighting, const RoomModels& rooms);
    static Look at_hour(const Look& noon, const Hour& hour);
    static Look in_season(const Look& usual, const Season& season);

    bool make_next(const RoomModels& rooms);
    bool is_as_painted() const;  // whether the pictures of the trees are still there and as large as this quality has them
    bool paint_next();
    void paint(int look, Silhouette& outline);
    void forget_shapes();
    void build(const RoomModels& rooms);
    double away(double x, double y) const;     // from the nearest room
    double edge(const RoomModels& rooms, double x, double y) const;
    double ground(double x, double y, double away) const;
    double land_at(const RoomModels& rooms, double x, double y, double far) const;  // and with them: over the rim of a room it lies right on that
    double woods(double x, double y, double away) const;
    void grow();
    double inside(double x, double y) const;  // how far from there it is to where no room is, if that is not far
    void add_land(const RoomModels& rooms);
    void add_trees(const RoomModels& rooms);
    void draw_sky(const Frame& frame);
    void draw_land(const Frame& frame, const Look& look);
    enum Trees { kInsides, kWhole, kOutlines };
    void draw_trees(const Frame& frame, const Look& look, Trees which);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    Heights castle_;
    CloudBanks clouds_;
    SkyStars stars_;
    int page_shader_ = -1, tree_shader_ = -1, land_shader_ = -1, sky_shaders_[2] = {-1, -1};  // the second one is for the full qualities
    int page_ = 0, page_wide_ = 0, page_high_ = 0, land_ = 0, trees_mesh_ = 0;
    // How much of its picture there each kind of tree fills, in parts of that: to both sides of the middle alike, because half of them are turned around, and from
    // below to above. Woods are many trees deep, and nobody sees by how little their empty edges overlap.
    struct Filled {
        double beside = 0.5, low = 0, high = 1;
    };
    Filled filled_[kGroveLooks];
    struct Plot {  // of the land: its quads, and between which heights it lies
        uint32_t first, count;
        Rectangle place;
        double low, high;
    };
    std::vector<Plot> plots_;
    std::vector<Room> rooms_;       // around which all of that lies
    bool forest_ = false;
    double level_ = 0;              // how high their rims are
    std::vector<Tree> trees_;
    int painted_ = 0;               // so many steps of their pictures are done
    // Only until then
    std::optional<WoodMaker> maker_;
    std::vector<Corner> leaves_[kLobeKinds][kLobeVariants], stem_;
    int leaf_meshes_[kLobeKinds][kLobeVariants] = {}, stem_mesh_ = 0;
};

}  // namespace beyond
