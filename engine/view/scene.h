// Makes one picture of the rooms: the relief with the flat pictures of its floors on it, the scenery, and everything that stands there.
// docs/VIEW.md has the order in which it draws, and why.
//
// The colours on its canvas are four fifths of what they mean, so that something that shines can be brighter than white, and alpha is the
// row of the picture in which something stands, for the lens.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/solid_things.h"
#include "view/camera.h"
#include "view/door_drawing.h"
#include "view/falls.h"
#include "view/figure_page.h"
#include "view/fireworks_drawing.h"
#include "view/fitting.h"
#include "view/glows.h"
#include "view/grove.h"
#include "view/light_map.h"
#include "view/lighting.h"
#include "view/effects.h"
#include "view/look.h"
#include "view/mirror.h"
#include "view/paint_box.h"
#include "view/particle_drawing.h"
#include "view/plant_page.h"
#include "view/prints.h"
#include "view/rain_drawing.h"
#include "view/returned_light.h"
#include "view/snowfall.h"
#include "view/rills.h"
#include "view/roofs.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/shade_maps.h"
#include "view/shadows.h"
#include "view/stage.h"
#include "view/stairwell.h"
#include "view/standing.h"
#include "view/structure.h"
#include "view/shafts.h"
#include "view/sunbeams.h"
#include "view/distant_view.h"
#include "view/things.h"
#include "view/tile_light.h"
#include "view/trail.h"
#include "view/wall_things.h"
#include "view/water.h"
#include "view/tall_windows.h"
#include "view/window_drawing.h"

namespace beyond {

class Scene {
public:
    static constexpr int kWidth = 256, kHeight = 224;  // what the game's camera shows of the room

    Scene(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms);

    // The canvases
    void open(Quality quality);
    void close();
    void lay_anew() { graphics_.set_fleeting(flat_); }  // The flat pictures belong to one picture. The title keeps them
    // That of the finished scene, after the camera has been told how much it shows. At any time, everything else stays as it is.
    void set_size(const Size& size);
    const Size& size() const { return size_; }
    Skins& skins() { return structure_.skins(); }  // for the workshop, and so are
    ShadeMaps& shades() { return shades_; }        // the shadows of what stands still, and
    PlantPage& plants() { return plants_; }        // the pictures of plants, which only the lighter qualities have,
    ReturnedLight& returned() { return returned_; }  // and what comes back from the walls and floors
    void draw_plants_for(bool rain);               // This night or day is what those are for, on the present floor.
    const ShadeMaps& shades() const { return shades_; }
    const Shadows& shadows() const { return shadows_; }  // of what moves,
    const SolidThings& bodies() const { return bodies_; }  // and the solid ones among that
    std::vector<Vector> flames_on_walls() const { return hung_.flames(); }  // in the last picture
    // Gives the flat pictures more pixels, for drawings that have as many (Atlas::fine). That empties them.
    void refine(float fine);
    // For pictures of plants that are not for the game's camera, right after open().
    void see_plants_from(const PlantSight& sight) { plants_.look_from(sight); }

    TiltedCamera camera;
    Atlas atlas;
    Roofs roofs;  // these two want to see some of the game's tile maps
    Water water;

    // Before there is a picture of rooms that stay: a portion of what they need besides their models, for a canvas of that size, and the night in the
    // rain. False if nothing was left to do.
    bool prepare(const Size& size);
    // Right after open(): what another scene in the same quality has painted for the same pictures does not have to be painted again.
    void learn(const Scene& other) { structure_.learn(other.structure_); }
    // At the beginning of a picture: what the game's camera sees, with this place in its upper left corner.
    void begin(double x, double y, int passed = 1);
    // The flat pictures are drawn between these two, which set the canvas for them and take it back.
    void begin_flat(Atlas::Place place);
    void end_flat() { graphics_.reset_target(); }
    TileLight tile_light() const { return {graphics_, shaders_[ShaderSet::kTiles]}; }  // for the tiles of the game on them
    // Makes one of them empty again.
    void clear_flat(Atlas::Place place);
    // What we have painted over what one walks on (ground_painter.h), right after the game has drawn everything that belongs to it.
    void lay_ground(bool upper);
    // Takes the black lines out of what one of its maps has just drawn on one of them (skins.h).
    void take_lines(Atlas::Place place, int map) const { structure_.take_lines(place, map); }
    // This part of a floor stays as the game draws it, and the skin of what lies below does not show through (structure.h).
    void leave(Atlas::Place place, const Rectangle& part, uint8_t kind = 0) { structure_.leave(place, part, kind); }
    // A piece of it that we have painted (floor_pieces.h), in place of what the game draws there.
    void lay(Atlas::Place place, const FloorPiece& piece) { structure_.lay(place, piece); }
    // The leaves of doors that move, right after the game has drawn its own pictures of them.
    void lay_doors(bool upper);

    // Somebody else draws there.
    struct Guest {
        void* self = nullptr;
        void (*draw)(void* self) = nullptr;
    };
    struct Contents {
        std::vector<Stand>& stands;  // in order. Those that are solid get their place on the canvas
        const std::vector<Fall>& falls;
        const Lighting& lighting;
        const Stage& stage;
        const Effects& effects;
        int64_t time = 0;            // counts the steps of the game
        bool sky = false;            // there is nothing but the night below the upper floor
        bool has_link = false;
        double link_x = 0, link_y = 0;
        double left_x = 0, left_y = 0;  // so far he still has to go from where this picture shows him (between.h)
        Guest behind = {};           // what lies behind all rooms, over the whole view, which has the size of the camera's picture
        Guest on_lower = {};         // and what is seen on the lower floor, below everything that stands there
        bool same_flat = false;      // the flat pictures are those of the picture before, with nothing new on them
        bool again = false;          // another picture of the same step (between.h). Whatever belongs to a step and not to a picture is there
        float early = 0;             // So many steps lies the picture before `time`, less than 1. The rest has been moved back by as much
        int rows = 0;                // the pictures of plants are painted for a canvas with so many. 0: for this one
        const Rain* rain = nullptr;  // and what flies through the air, instead of that of the effects
        const std::vector<Particle>* flying = nullptr;
        const Kinds* kinds = nullptr;  // for a picture that says what everything is, between its begin() and end()
        Grove* grove = nullptr;      // the forest around the rooms of the title,
        Colour air = {};             // and the light of the air that lies before all that is far away there
        Guest screens = {};          // what the screens of the arcade show, on their places of the canvas with the flat pictures
        int last = 0;                // the picture before this one, blurred (Lens::blurred)
    };
    // Draws all of it. Gives the canvas with the scene.
    int draw(const Contents& contents);
    // The same for the stair between two floors, instead of the rooms.
    int draw_stair(Stairwell& stairwell, int64_t time);

private:
    static Density density_of(const TiltedCamera& camera, const Size& size) { return {static_cast<float>(size.width / camera.width()), static_cast<float>(size.height / camera.height())}; }
    PlantSet plants_in(const Contents& contents) const;
    bool has_mirrors(const Lighting& lighting) const;
    const RoomModel* room_of_player(const Contents& contents) const;  // or none
    void lay(const Frame& frame, const Contents& contents);
    void finish_flat(const Contents& contents);
    void draw_back(const Frame& frame, bool sky);
    void draw_rows(const Frame& frame);
    void mark_rooms(const Frame& frame);
    void draw_dark();
    void draw_floors(const Frame& frame, const Contents& contents);
    void draw_storeys(const Frame& frame);
    void drape(const Frame& frame, Relief::Pass first, Relief::Pass last);
    void drape_room(const Frame& frame, const RoomModel& room, Relief::Pass pass);
    void draw_falls(const Frame& frame, Falls::Part part);
    void draw_mist(const Frame& frame);
    void draw_fireworks(const Frame& frame, bool in_water);
    void look_at_all();
    void look_at_room();

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    SolidThings bodies_;
    PaintBox paints_;
    FigurePage figures_;
    PlantPage plants_;
    Structure structure_;
    Falls falls_;
    Rills rills_;
    ShadeMaps shades_;
    ReturnedLight returned_;
    Shadows shadows_;
    LightMap light_map_;
    Mirror mirror_;
    ParticleDrawing air_;
    FireworksDrawing sparks_;
    Glows glows_;
    Sunbeams sunbeams_;
    Shafts shafts_;
    WindowDrawing windows_;
    TallWindows tall_windows_;
    DistantView distant_view_;
    RainDrawing rain_;
    Snowfall snowfall_;
    DoorDrawing doors_;
    WallThings hung_;
    Standing standing_;
    Trail trail_;
    Prints prints_;
    Quality quality_ = Quality::kSmallest;
    Size size_;
    int flat_ = 0, canvas_ = 0;
    float stars_ = 0;  // how bright they are
    int passed_ = 1;   // steps since the last picture
};

}  // namespace beyond
