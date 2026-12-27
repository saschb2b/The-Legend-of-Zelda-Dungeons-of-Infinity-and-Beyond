// Draws what stands in the rooms, things and scenery, from the back to the front, so that everything hides what is behind it.
//
// Something solid is a model like scenery (solid_things.h), and everything else stands like a card (figures.h).
#pragma once

#include "draw/graphics.h"
#include "view/air_marks.h"
#include "view/door_drawing.h"
#include "view/figures.h"
#include "view/fire_drawing.h"
#include "view/flame_drawing.h"
#include "view/fog.h"
#include "view/glaze.h"
#include "view/glows.h"
#include "view/grove.h"
#include "view/look.h"
#include "view/particle_drawing.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/shadows.h"
#include "view/structure.h"
#include "view/things.h"
#include "view/wall_things.h"

namespace beyond {

class Standing {
public:
    // `air` has what flies between the things, `doors` what is in the doors of the rooms, `hung` what changes on their walls, and `glows` the
    // light that belongs to some things.
    Standing(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms, ParticleDrawing& air, DoorDrawing& doors, WallThings& hung, Glows& glows)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), figures_(graphics, shaders, rooms), air_(air), doors_(doors), hung_(hung),
          glows_(glows), fog_(graphics, shaders), fires_(graphics, shaders, rooms), flames_(graphics, shaders), glaze_(graphics) {}

    void close() { fires_.close(); }

    // Before a picture. What the surfaces look like, or nullptr, the shadows, the canvas with the light on the floors, or 0, and the forest
    // around the rooms of the title, or nullptr.
    struct Canvases {
        const Structure* structure = nullptr;
        const Shadows* shadows = nullptr;
        int light = 0;
        Grove* grove = nullptr;
    };
    void begin(const Frame& frame, const Canvases& canvases);
    // The things of a level and between them the scenery of some groups: none if the last comes before the first.
    struct Groups {
        int first = 0, last = -1;
    };
    void draw(const Frame& frame, int level, RoomModels::Which which, Groups groups);
    void draw_on_walls(const Frame& frame);
    void draw_masses(const Frame& frame) { draw_storeys(frame, true); }  // the solid stone around the rooms (wall_mass.h),
    void draw_storeys(const Frame& frame) { draw_storeys(frame, false); }  // and what rises over their walls (upper_storey.h)
    // The player, and who stands close behind the edge of a floor above, once more after everything that may hide them.
    void draw_hidden(const Frame& frame);
    void draw_on_faces(const Frame& frame, bool upper);

private:
    enum Using { kNothing, kScenery, kStoreys, kBodies, kPlants, kGrownThings, kMeadow };  // the shader that is ready, and for what
    void use(const Frame& frame, Using what);
    void draw_storeys(const Frame& frame, bool masses);
    void prepare(const Frame& frame, Using what);
    void put_weathercock(const Frame& frame);
    void put_veil(double row);
    void put_kept(float part) const;
    Area below_load(const Frame& frame) const;
    void draw_scenery(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to);
    void draw_among_trees(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to);
    void draw_near_trees(const Frame& frame, RoomModels::Which which, double from, double to, float mark);
    void draw_groups(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to);
    void draw_group(const Frame& frame, RoomModels::Which which, Props::Group group, double from, double to);
    void begin_meadow(Groups groups);
    bool has_meadow(const Frame& frame, RoomModels::Which which, double to) const;  // whether there is some up to a row that is not drawn yet
    void draw_meadow(const Frame& frame, RoomModels::Which which, double to);
    void draw_kind(const Frame& frame, RoomModels::Which which, Props::Group group, Props::Kind kind, double from, double to);
    void draw_hung(const Frame& frame, bool on_top);
    void draw_leaves(const Frame& frame, Props::Group group, RoomModels::Which which = RoomModels::kEvery);
    void draw_thing(const Frame& frame, const Stand& stand);
    void draw_body(const Frame& frame, const Stand& stand);
    void draw_glaze(const Frame& frame, const Stand& stand);
    void draw_light_on(const Frame& frame, const Stand& stand, int flat);
    void draw_flame(const Frame& frame, const Stand& stand);
    void look_at(const Frame& frame, const Matrix& view);
    float row_of(const Frame& frame, double x, double y, double z) const;
    float mark_of(const Frame& frame, const Stand& stand) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Figures figures_;
    ParticleDrawing& air_;
    Canvases canvases_;
    DoorDrawing& doors_;
    WallThings& hung_;
    Glows& glows_;
    Fog fog_;
    FireDrawing fires_;
    FlameDrawing flames_;
    Glaze glaze_;
    AirMarks marks_;
    Using using_ = kNothing;
    Using known_[4] = {kNothing, kNothing, kNothing, kNothing};  // what the values are for that those of bodies, plants, the meadow and storeys have in this picture
    Meadow::Layer layer_ = Meadow::kLayers;  // of the meadow, that belongs to what is being drawn. kLayers for none
    double grown_ = 0;                       // and up to which row it is there already
};

}  // namespace beyond
