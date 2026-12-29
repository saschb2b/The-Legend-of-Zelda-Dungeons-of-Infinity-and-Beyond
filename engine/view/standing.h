// Draws what stands in the rooms, things and scenery, from the back to the front, so that everything hides what is behind it.
//
// Something solid is a model like scenery (solid_things.h), and everything else stands like a card (figures.h).
#pragma once

#include "draw/graphics.h"
#include "view/air_marks.h"
#include "view/broken_drawing.h"
#include "view/door_drawing.h"
#include "view/figures.h"
#include "view/fire_drawing.h"
#include "view/flame_drawing.h"
#include "view/fog.h"
#include "view/glows.h"
#include "view/ground_fog.h"
#include "view/grove.h"
#include "view/look.h"
#include "view/particle_drawing.h"
#include "view/pool_drawing.h"
#include "view/ice_drawing.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/thinning.h"
#include "view/shadows.h"
#include "view/structure.h"
#include "view/things.h"
#include "view/wall_things.h"

namespace beyond {

class Standing {
public:
    // `air` has what flies between the things, `broken` what lies there in pieces or is about to, `doors` what is in the doors of the rooms, `hung` what
    // changes on their walls, `swinging` what swings there, `glows` the light that belongs to some things, and `mist` the fog in which they stand.
    Standing(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms, ParticleDrawing& air, BrokenDrawing& broken, DoorDrawing& doors, WallThings& hung, const HungThings& swinging, Glows& glows, GroundFog& mist)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), figures_(graphics, shaders, rooms), air_(air), broken_(broken), doors_(doors), hung_(hung),
          swinging_(swinging), glows_(glows), fog_(graphics, shaders, rooms), mist_(mist), fires_(graphics, shaders, rooms), flames_(graphics, shaders), pool_(graphics, shaders, rooms), ice_(graphics, shaders) {}

    void close() { fires_.close(); }

    // Before a picture. What the surfaces look like, or nullptr, the shadows, the canvas with the light on the floors, or 0, and the forest
    // around the rooms of the title, or nullptr.
    struct Canvases {
        const Structure* structure = nullptr;
        const Shadows* shadows = nullptr;
        int light = 0;
        Grove* grove = nullptr;
        const Thinning* thinning = nullptr;  // for an eye that goes around the player: what stands before him
    };
    void begin(const Frame& frame, const Canvases& canvases);
    // The things of a level and between them the scenery of some groups: none if the last comes before the first.
    struct Groups {
        int first = 0, last = -1;
    };
    void draw(const Frame& frame, int level, RoomModels::Which which, Groups groups);
    void draw_on_walls(const Frame& frame);
    void draw_masses(const Frame& frame) { draw_storeys(frame, kMasses); }  // the solid stone around the rooms (wall_mass.h),
    void draw_storeys(const Frame& frame) { draw_storeys(frame, kRising); }  // what rises over their walls (upper_storey.h)
    void draw_over_ways(const Frame& frame);                               // and what lies over the ways out of them in place of a top (Hall::bury)
    // The player, and who stands close behind the edge of a floor above, once more after everything that may hide them.
    void draw_hidden(const Frame& frame);
    void draw_on_faces(const Frame& frame, const Structure& structure, bool upper);
    // For an eye that goes around the player (Graphics::set_depth) in place of all these: what stands in the rooms before their floors, so that nothing is worked
    // out of what it hides, and then everything else that hides something. After that the shades and lights that lie on that, and then what shines and drifts before it.
    void draw_bodies(const Frame& frame);
    void draw_solid(const Frame& frame);
    void draw_shades(const Frame& frame);
    void draw_thin(const Frame& frame);
    void draw_soft(const Frame& frame);

private:
    enum Using { kNothing, kScenery, kStoreys, kBodies, kPlants, kGrownThings, kMeadow, kPaintedThings };  // the shader that is ready, and for what
    ShaderSet::Kind shader_for(Using what) const;
    void use(const Frame& frame, Using what);
    void put_lean(const Frame& frame, bool on_wall);
    static bool is_on_wall(Props::Group group);
    enum OfStoreys { kMasses, kRising, kLyingThere };  // the last one only for an eye that goes around him: the shades and the light on what stands free up there
    void draw_storeys(const Frame& frame, OfStoreys what);
    void begin_storey(const Frame& frame, const RoomModel& room, Using with);
    void prepare(const Frame& frame, Using what);
    void put_kept_lamps(const Frame& frame, const Vector& middle, bool low) const;
    void put_weathercock(const Frame& frame);
    void put_veil(double row);
    void put_kept(float part) const;
    void put_glow(const StoreyGlow::Beat* beat, const Colour& hue) const;
    Area below_load(const Frame& frame, int hero) const;
    void draw_scenery(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to);
    void draw_among_trees(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to);
    void draw_near_trees(const Frame& frame, RoomModels::Which which, double from, double to, float mark);
    void draw_groups(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to);
    void draw_group(const Frame& frame, RoomModels::Which which, Props::Group group, double from, double to);
    void begin_meadow(Groups groups);
    bool has_meadow(const Frame& frame, RoomModels::Which which, double to) const;  // whether there is some up to a row that is not drawn yet
    void draw_meadow(const Frame& frame, RoomModels::Which which, double to);
    void draw_kind(const Frame& frame, RoomModels::Which which, Props::Group group, Props::Kind kind, double from, double to);
    void draw_at_once(const Frame& frame, Props::Group group, Props::Kind kind);
    void put_kind(const Frame& frame, const RoomModel& room, Props::Group group, Props::Kind kind, double from, double to, float light = 1);
    // `draw` is called three times: for its depths, for as much of its faces as is left, and with true for its shades, which go with it.
    template <typename Draw>
    void draw_less(const Frame& frame, float much, bool is_fixed, Draw&& draw);
    void draw_thin_piece(const Frame& frame, const RoomModel& room, const Props::Whole& whole, float much);
    void draw_thin_stand(const Frame& frame, const Stand& stand, float much);
    void draw_hung(const Frame& frame, bool on_top);
    void draw_leaves(const Frame& frame, Props::Group group, RoomModels::Which which = RoomModels::kEvery);
    void draw_thing(const Frame& frame, const Stand& stand);
    void draw_alone(const Frame& frame, const Stand& stand);
    static Matrix room_of(const Frame& frame, const Stand& stand);
    void draw_body(const Frame& frame, const Stand& stand, SolidThings::How how = SolidThings::kSeen);
    void draw_broken(const Frame& frame, double until, bool only_glass = false);
    void draw_light_on(const Frame& frame, const Stand& stand, int flat);
    void draw_flame(const Frame& frame, const Stand& stand, float left = 1);
    void look_at(const Frame& frame, const Matrix& view);
    float row_of(const Frame& frame, double x, double y, double z) const;
    float mark_of(const Frame& frame, const Stand& stand) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Figures figures_;
    ParticleDrawing& air_;
    BrokenDrawing& broken_;
    Canvases canvases_;
    DoorDrawing& doors_;
    WallThings& hung_;
    const HungThings& swinging_;
    Glows& glows_;
    Fog fog_;
    GroundFog& mist_;
    FireDrawing fires_;
    FlameDrawing flames_;
    PoolDrawing pool_;
    IceDrawing ice_;
    AirMarks marks_;
    Using using_ = kNothing;
    Using known_[5] = {kNothing, kNothing, kNothing, kNothing, kNothing};  // what the values are for that those of bodies, plants, the meadow, storeys and painted things have in this picture
    bool leans_[3] = {true, true, true};     // whether bodies, plants and meadow shaders currently lean with walls (for an eye behind him)
    Meadow::Layer layer_ = Meadow::kLayers;  // of the meadow, that belongs to what is being drawn. kLayers for none
    double grown_ = 0;                       // and up to which row it is there already
    const Thinning* thins_ = nullptr;        // What of the scenery is on its way out comes later (draw_thin).
};

}  // namespace beyond
