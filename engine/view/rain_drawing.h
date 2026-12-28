// Draws rain (rain.h), all of it with one call, over everything that stands in a room. That is where it belongs: whatever a drop falls
// on is seen, so nothing can be in front of the drop.
#pragma once

#include "draw/graphics.h"
#include "view/afloat.h"
#include "view/look.h"
#include "view/rain.h"
#include "view/shader_set.h"

namespace beyond {

class RainDrawing {
public:
    RainDrawing(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}
    void draw(const Frame& frame, const Rain& rain);
    // The mist over this part of the ground, which comes before everything that stands there. It gets thick south of a row, and may do so everywhere to
    // one side of a column (1 is east of it, -1 west).
    struct Begin {
        double row = 0, column = 0, side = 0;
    };
    void draw_mist(const Frame& frame, const Rectangle& room, const Begin& begin);

private:
    enum Kind { kStroke, kDot, kRing, kColumn, kWave };
    struct Point {
        float x = 0, y = 0;
    };
    bool is_seen(const TiltedCamera::Point& at) const;
    bool is_too_near(double x, double y, double z);
    void find_calm(const Rain& rain);
    float calmed(float x, float y, float least) const;
    Colour light_at(float x, float y, float z, float spark) const;
    uint32_t packed(const Colour& colour, float strength) const;
    void add(Kind kind, const Point (&corners)[4], uint32_t colour, float age, int seed);
    void add_line(Kind kind, Point from, Point to, float wide, const Colour& colour, float strength);
    void add_drop(const Rain::Drop& drop);
    void add_bead(const Rain::Bead& bead);
    void add_trace(const Rain::Trace& trace);
    void add_run(const Rain::Trace& trace);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    // Of the picture that is drawn now
    const Frame* frame_ = nullptr;
    Graphics::Plain plain_{};
    float wide_ = 0, high_ = 0;  // what the camera shows
    Colour sky_;          // the light on every drop that no lamp is near
    float open_ = 1;      // how long the picture is exposed. In a flash of lightning the drops seem to stand still
    float finest_ = 1;    // the width of a pixel of the canvas, in pixels of the game
    float early_ = 0;     // see Rain::look_back
    std::vector<Rectangle> calm_;  // where somebody stands
    // For an eye that goes around the player: how large things are where he is, and how far away is what is added now
    float usual_ = 1;
    double far_ = 0;
    Afloat afloat_;
};

}  // namespace beyond
