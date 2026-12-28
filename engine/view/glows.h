// Draws the light that belongs to a staged moment alone (stage.h, Glow): on a floor, in the air, or right over the picture of a thing.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"
#include "view/shadows.h"
#include "view/stage.h"
#include "view/things.h"

namespace beyond {

class Glows {
public:
    Glows(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // nullptr if lamps throw no shadows.
    void begin(const Shadows* shadows) { shadows_ = shadows; }
    enum Where { kOnLowerFloor, kOnUpperFloor, kInAir };
    void draw(const Frame& frame, Where where);
    // Those that belong to this thing: behind it before it is drawn, over it when that has just been done. Over a picture their places are in the
    // flat one. A chest is before most of the light of what comes out of it.
    enum Side { kBehind, kOver };
    void draw_at(const Frame& frame, const Stand& stand, Side side, float left = 1);  // so much of it
    static bool has(const Frame& frame, const Stand& stand, Side side);
    // Where one of them stands: in the picture of its thing, or, if that has a body, at its own place. `find`: what comes out of that chest, or nullptr
    static Matrix place_of(const TiltedCamera& camera, const Glow& glow, const Stand& stand, const Stand* find, Side side);
    // The upright picture of rays goes into the floor, and an eye that goes around would see a line there. So many halves of its width the floor is below their middle:
    // they end before it. `spot`: where it stands, `floor`: how high that is
    static constexpr float kNoFloor = 9;
    static float floor_under(const TiltedCamera& camera, const Glow& glow, const Spot& spot, double floor);

private:
    void draw(const Frame& frame, const Glow& glow, const Matrix& view, float left, float under);
    float over_chest() const;
    void lay_carpet(const Glow& glow);
    void put_shadows(const Frame& frame, const Glow& glow);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const Shadows* shadows_ = nullptr;
};

}  // namespace beyond
