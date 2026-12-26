// Bands of light behind things that move, like a sword or a shot: where their two edges were in the last steps. The newest part is the
// brightest. Plain data in and out.
#pragma once

#include <vector>

#include "view/particle_drawing.h"
#include "view/particles.h"

namespace beyond {

struct Band {
    struct Node {
        float x[2] = {}, y[2] = {}, z[2] = {};  // of both edges
        float age = 0;       // in steps
        float row = 0;       // see Particle::Depth
        float way = 0;       // from its beginning, along it
        bool first = false;  // of a new one
    };
    enum Kind : uint8_t {
        kTrail,              // brightest in its middle, to which it gets narrower as it ages
        kBlade,              // brightest close to its second edge, to which it gets narrower as it ages, like a moon. Both ends are points
    };

    int id = 0;              // of the instance that draws it
    Kind kind = kTrail;
    Particle::Depth depth;
    Colour colour, hot;      // the second one is the newest part
    float life = 8, strength = 1;
    float covers = 0;        // how much of what is behind it is not seen. 0 is light alone
    std::vector<Node> nodes;

    // Two points of the room are its edges. What follows is so many pixels further along its way, and may have been there some steps ago.
    void begin(const Particle& one, const Particle& other);
    void go_on(const Particle& one, const Particle& other, float further, float age = 0);
};

class Bands {
public:
    void clear() { all_.clear(); }
    // The one of an instance, which is a new one if there is none yet.
    Band& find(int id, const Particle::Depth& depth);
    // So many steps later
    void step(int steps);
    // Cut into pieces that can be drawn, as they were so many steps before the last one, less than 1 (between.h)
    void cut(float early, std::vector<ParticleDrawing::Piece>& pieces) const;

private:
    std::vector<Band> all_;
    int steps_ = 0;  // that the last ones were, and so old is what was added right before them
};

}  // namespace beyond
