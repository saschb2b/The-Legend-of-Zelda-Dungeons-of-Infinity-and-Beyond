// The weather over the title's place (valley.h): rain, what that does where it lands, and leaves that the wind carries away. It only rains
// where the camera looks.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/lamps.h"
#include "view/particles.h"
#include "view/quality.h"
#include "view/rain.h"
#include "view/rings.h"
#include "view/season.h"
#include "view/valley.h"

namespace beyond {

class Weather {
public:
    // `noise` is the picture that the shaders have. The puddles are where it says.
    void open(Quality quality, const Pixels& noise);
    void clear();

    struct Now {
        const TiltedCamera& camera;
        const std::vector<Valley::Crown>& crowns;  // that keep the rain off
        double time = 0;                 // in steps
        double storm = 0;                // from 0, no rain at all, to 1
        double wind = 1;                 // of the mood
        bool still = false;              // the moment of a flash of lightning, in which the drops seem to stand still
        double hero_x = 0, hero_y = 0;   // where his feet are
        const Lamps* lamps = nullptr;    // embers rise from their flames
        Season season = {};              // of the year. In autumn the wind brings golden leaves
    };
    void step(const Now& now);

    void look_back(float early);
    const Rain& rain() const { return rain_; }
    const std::vector<Particle>& leaves() const { return rain_.early() > 0 ? earlier_ : leaves_.all(); }

private:
    static Cover find(const void* self, float across, float down);
    void rain_once(const Now& now, double time);
    void send_to_rings(const Rain::Sky& sky, const Now& now);
    void drip(const Now& now);
    void blow(const Now& now, double time);

    Quality quality_ = Quality::kSmallest;
    Rain rain_;
    Rings rings_;
    Particles leaves_{80};
    std::vector<Particle> earlier_;
    Dice dice_;
    const Now* now_ = nullptr;              // while a step is worked out
    std::vector<Rain::Body> bodies_;        // the hero
    double last_ = -1;
};

}  // namespace beyond
