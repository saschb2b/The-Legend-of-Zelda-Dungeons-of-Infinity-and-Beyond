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
#include "view/fitting.h"
#include "view/glows.h"
#include "view/light_map.h"
#include "view/lighting.h"
#include "view/effects.h"
#include "view/look.h"
#include "view/mirror.h"
#include "view/moment.h"
#include "view/particle_drawing.h"
#include "view/plant_page.h"
#include "view/prints.h"
#include "view/rain_drawing.h"
#include "view/rills.h"
#include "view/roofs.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/shadows.h"
#include "view/stage.h"
#include "view/standing.h"
#include "view/structure.h"
#include "view/things.h"
#include "view/trail.h"
#include "view/wall_things.h"
#include "view/water.h"

namespace beyond {

class Scene {
public:
    static constexpr int kWidth = 256, kHeight = 224;  // what the game's camera shows of the room

    Scene(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms);

    // The canvases
    void open(Quality quality);
    void close();
    // That of the finished scene, after the camera has been told how much it shows. At any time, everything else stays as it is.
    void set_size(const Size& size);
    const Size& size() const { return size_; }
    // For pictures of plants that are not for the game's camera, right after open().
    void see_plants_from(const PlantSight& sight) { plants_.look_from(sight); }

    TiltedCamera camera;
    Atlas atlas;
    Roofs roofs;  // these two want to see some of the game's tile maps
    Water water;

    // At the beginning of a picture: what the game's camera sees, with this place in its upper left corner.
    void begin(double x, double y);
    // The flat pictures are drawn between these two, which set the canvas for them and take it back.
    void begin_flat(Atlas::Place place);
    void end_flat() { graphics_.reset_target(); }
    // Makes one of them empty again.
    void clear_flat(Atlas::Place place);
    // What we have painted over the floors of dungeons (wear.h), right after the game has drawn them there.
    void lay_wear(bool upper);

    // Somebody else draws there.
    struct Guest {
        void* self = nullptr;
        void (*draw)(void* self) = nullptr;
    };
    struct Contents {
        std::vector<Stand>& stands;  // in order. Those that are solid get their place on the canvas
        const std::vector<Fall>& falls;
        const Lighting& lighting;
        const Moment& moment;
        const Stage& stage;
        const Effects& effects;
        int64_t time = 0;            // counts the pictures
        bool sky = false;            // there is nothing but the night below the upper floor
        bool has_link = false;
        double link_x = 0, link_y = 0;
        Guest behind = {};           // what lies behind all rooms, over the whole view, which has the size of the camera's picture
        Guest on_lower = {};         // and what is seen on the lower floor, below everything that stands there
        bool same_flat = false;      // the flat pictures are those of the picture before, with nothing new on them
        const Rain* rain = nullptr;  // and what flies through the air, instead of that of the effects
        const std::vector<Particle>* flying = nullptr;
    };
    // Draws all of it. Gives the canvas with the scene.
    int draw(const Contents& contents);

private:
    bool has_mirrors(const Lighting& lighting) const;
    void finish_flat(const Contents& contents);
    void draw_back(const Frame& frame, bool sky);
    void draw_floors(const Frame& frame, const Contents& contents);
    void drape(const Frame& frame, Relief::Pass first, Relief::Pass last);
    void drape_room(const Frame& frame, const RoomModel& room, Relief::Pass pass);
    void draw_falls(const Frame& frame, Falls::Part part);
    void draw_mist(const Frame& frame);
    void draw_shaft(const Moment& moment);
    void look_at_all();
    void look_at_room();

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    SolidThings bodies_;
    FigurePage figures_;
    PlantPage plants_;
    Structure structure_;
    Falls falls_;
    Rills rills_;
    Shadows shadows_;
    LightMap light_map_;
    Mirror mirror_;
    ParticleDrawing air_;
    Glows glows_;
    RainDrawing rain_;
    DoorDrawing doors_;
    WallThings hung_;
    Standing standing_;
    Trail trail_;
    Prints prints_;
    Quality quality_ = Quality::kSmallest;
    Size size_;
    int flat_ = 0, canvas_ = 0;
    float stars_ = 0;  // how bright they are
};

}  // namespace beyond
