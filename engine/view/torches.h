// The two torches on the outer wall of the castle that only this view knows: they burn beside the place where one can get in, and fight
// with wind and rain.
#pragma once

#include <array>
#include <vector>

#include "draw/graphics.h"
#include "view/burning.h"
#include "view/lamps.h"
#include "view/shader_set.h"

namespace beyond {

class RoomModels;
class TiltedCamera;
class World;

class Torches {
public:
    Torches(World& world, const RoomModels& rooms);

    // Before a picture, whose time the shaders count like that. In every other place than before the castle there are none.
    void update(bool there, float time, const Burning& burning);

    struct Torch {
        float x = 0, y = 0, z = 0;  // the bowl, on the wall
        int own = 0;                // the number of its flame (burning.h), and how that burns now
        Burning::Moment now;
        float blow = 0;             // the wind there,
        float left = 1;             // how much of the flame that leaves,
        float strength = 1;         // and all of it together
        // What it throws on the wall behind it, and what reaches the ground, the leaves and whoever stands there. One lamp in front of the wall
        // would light all of it alike.
        std::array<Lamp, 2> lamps() const;
    };
    const std::vector<Torch>& all() const { return torches_; }
    double row() const;  // of the ground below them, or infinity if there are none

    void draw(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera, float time) const;

private:
    const RoomModels& rooms_;
    const int gate_;  // the cracked place in the wall, or -1
    std::vector<Torch> torches_;
};

}  // namespace beyond
