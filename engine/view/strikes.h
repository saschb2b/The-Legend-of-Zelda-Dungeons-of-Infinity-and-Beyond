// The eye behind the player does not see who strikes at him from behind it or from beside its picture. His shadow falls into the picture on that side then, and
// from what burns its light. Nothing points there and nothing is written, and there is nothing of it as soon as one sees him.
#pragma once

#include <cstddef>
#include <vector>

#include "view/camera.h"

namespace beyond {

class Strikes {
public:
    // What the scripts say in a step (NovaThird_Warn): something comes at him from that place, and is so near by now, from 0 to 1.
    struct Strike {
        int who;
        double x, y, height;
        float near;
        bool shines;
    };
    void tell(const Strike& strike);
    // Before the first picture of a step. So much of that eye's own picture there is while it flies to him or away.
    void update(const TiltedCamera::Follow& eye, double there, int passed);
    void clear() { told_.clear(), shown_.clear(); }

    // A place on the edge of the picture, from 0 to 1, and how much shadow and how much light comes from there
    struct Edge {
        float x = 0, y = 0, shade = 0, light = 0;
    };
    static constexpr size_t kMost = 3;  // the lens knows that many at once (lens_shaders.h)
    // The strongest first. False if there is none.
    bool edges(Edge (&edges)[kMost]) const;

    // What they do at a place of a picture that is so much wider than high: its colour times the first one and plus the second one. In the full qualities the
    // lens does the same at every pixel (lens_shaders.h).
    struct Cast {
        float times[3] = {1, 1, 1}, plus[3] = {0, 0, 0};
    };
    static Cast cast(const Edge (&edges)[kMost], float x, float y, float wider);

    // Where on the edge something is that the picture does not show, both from -1 to 1. False if it does.
    static bool place_on_edge(const TiltedCamera::Follow& eye, double x, double y, double z, double& across, double& up);

private:
    struct Shown {
        int who;
        double across, up;
        float much;
        bool shines;
    };
    std::vector<Strike> told_;
    std::vector<Shown> shown_;
};

}  // namespace beyond
