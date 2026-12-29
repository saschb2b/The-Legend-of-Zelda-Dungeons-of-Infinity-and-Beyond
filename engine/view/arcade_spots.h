// The lights that turn over the arcade. Three boxes stand on the rail of its gallery (storey_arcade.h), and before each a small mirror turns slowly: so the box stays as it is, and only its
// beam goes to and fro over the carpet. One sees the beam where there is haze in the air, softly, and nowhere close to an eye. Where it ends it makes the floor and whoever
// stands there a little brighter. The screens of the machines are always brighter than that.
//
// Where they are is worked out from the time alone, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/mood.h"
#include "view/shader_set.h"
#include "view/upper_storey.h"
#include "view/vector.h"

namespace beyond {

class TiltedCamera;

class ArcadeSpots {
public:
    // One box: at which wall of the hall and how far along that, around which place on the carpet its light goes and how far to both sides, and the steps until it is there again. All
    // places are those of the hall, from its corner on.
    struct Box {
        WallFrame::Side side;
        double along;
        Vector middle, swings;
        double period, begins;
        Colour colour;
    };
    static const std::vector<Box>& boxes();
    static Vector mirror_of(const Box& box, const UpperStorey::Run& run, bool is_around, double crown);  // `run`: of the storey, over whose gallery it stands
    static Vector lights_up(const Box& box, double time);  // the middle of its light on the floor

    // Before a picture. `hall`: its upper storey, or nullptr where there is none, `x` and `y`: its corner. A box over a wall that has none for this eye is not there. `open`: how much light there
    // is without them (Lighting::open)
    void update(const UpperStorey* hall, double x, double y, double time, float open);
    bool empty() const { return all_.empty(); }
    Colour on(double x, double y) const;  // what falls on somebody whose feet are there
    void draw_on_floor(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera) const;
    void draw_in_air(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera, float time) const;  // only in the full qualities, and for an eye in the hall with the ribbons

private:
    struct Beam {
        Vector from, to;
        Colour colour;
        double wide, deep;  // half of its light on the floor, across its way and along it
    };
    // Where a duct blows into the hall, and which way. Somebody has tied ribbons to the grille there.
    struct Mouth {
        Vector at, way;
    };
    void draw_ribbons(Graphics& graphics, const TiltedCamera& camera, double time) const;

    std::vector<Beam> all_;
    std::vector<Mouth> mouths_;
    double x_ = 0, y_ = 0;
};

}  // namespace beyond
