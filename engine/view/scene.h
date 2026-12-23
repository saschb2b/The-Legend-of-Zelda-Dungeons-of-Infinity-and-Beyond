// Makes one picture of a room: the relief with the flat pictures of its floors on it, the scenery, and everything that stands there.
// docs/VIEW.md has the order in which it draws, and why.
//
// With real light the colours on its canvas are four fifths of what they mean, so that something that shines can be brighter than white,
// and alpha is the row of the picture in which something stands, for the lens.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/camera.h"
#include "view/light_map.h"
#include "view/lighting.h"
#include "view/mirror.h"
#include "view/moment.h"
#include "view/rooms.h"
#include "view/scenery_look.h"
#include "view/shader_set.h"
#include "view/shadows.h"
#include "view/things.h"

namespace beyond {

class Scene {
public:
    static constexpr int kWidth = 256, kHeight = 224;  // what the game's camera shows of the room

    Scene(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), shadows_(graphics, shaders, rooms), light_map_(graphics, shaders, rooms),
          mirror_(graphics, shaders, rooms) {}

    // The canvases. `scale` is how many pixels in a row the finished scene has for one of the game.
    void open(int scale, Quality quality);
    void close();
    int width() const { return kWidth * scale_; }
    int height() const { return kHeight * scale_; }

    TiltedCamera camera;
    Atlas atlas;

    // At the beginning of a picture: what the game's camera sees, with this place in its upper left corner.
    void begin(double x, double y);
    // The flat pictures are drawn between these two, which set the canvas for them and take it back. A floor can look like water, a pool
    // is some, and whatever is dry is none, even if it is as blue. The flames of a wall light burn.
    enum Ground { kFloor, kPool, kDry, kFire };
    void begin_flat(Atlas::Place place, Ground ground);
    void end_flat() { graphics_.reset_target(); }

    // Draws `stands`, which must be in order, and everything else. `time` counts the pictures. Gives the canvas with the scene.
    int draw(const std::vector<Stand>& stands, const Lighting& lighting, const Moment& moment, int64_t time);

private:
    // One picture is made in four passes from the lower floor to the ceiling, each with a relief and the things above it.
    enum Pass { kAtLower, kAtUpper, kAtHigher, kAtTop, kPasses };

    // What all of them need to know.
    struct Frame {
        const std::vector<Stand>& stands;
        const Lighting& lighting;
        const Moment& moment;
        SceneryLook scenery;
        int64_t time;
    };

    bool is_lit() const { return quality_ != Quality::kSmallest; }
    void mark(Ground ground);  // what covers the flat picture from now on
    void draw_painted(const std::vector<Stand>& stands);
    void draw_back(const Frame& frame);
    void use_flat();
    void drape(const Frame& frame, Pass pass);
    void end_ceilings(const Frame& frame);
    template <typename Draw>
    void each_part(Relief::Pass pass, Draw&& draw) const { rooms_.each_part(pass, camera.y - 60, camera.y + kHeight + 40, draw); }
    void draw_things(const Frame& frame, Pass pass);
    void draw_thing(const Frame& frame, const Stand& stand);
    Area open_part(const Stand& stand) const;
    void draw_scenery(const Frame& frame, int group, double from, double to);
    void mark_walls(int group, double from, double to);
    void draw_shaft(const Moment& moment);
    void draw_rays(const Frame& frame, const Stand& stand);
    void draw_dust(int64_t time);
    void look(const Matrix& view);
    float row_of(double x, double y, double z) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Shadows shadows_;
    LightMap light_map_;
    Mirror mirror_;
    Quality quality_ = Quality::kSmallest;
    int scale_ = 4;
    int flat_ = 0, canvas_ = 0;
};

}  // namespace beyond
