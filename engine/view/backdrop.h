// What lies behind the title's place: the night with stars and a moon, clouds, mountains and the edge of a forest. They are pictures that
// stand far away, each at a distance of its own, so they move against each other when the camera does. Mist lies between them.
#pragma once

#include <vector>

#include "draw/drawing.h"
#include "view/camera.h"
#include "view/fitting.h"
#include "view/mood.h"
#include "view/quality.h"
#include "view/shader_set.h"

namespace beyond {

class Backdrop {
public:
    Backdrop(Drawing& drawing, const ShaderSet& shaders) : drawing_(drawing), graphics_(drawing.graphics), shaders_(shaders) {}

    // `sprite` is the number of its pictures (tools/place_pictures.py). One pixel of the game is so many of the window: a small one shows
    // them from a copy that is not as fine, so that nothing shimmers when they move.
    void open(Quality quality, int sprite, double unit);
    void close();
    // Its shaders for this quality.
    std::vector<int> shaders(Quality quality);

    struct Weather {
        double open = 0;    // how far the clouds are away from the moon
        double moon = 0;    // how far that stands beside its place
        double flash = 0;   // of lightning
        double bolt = 0;    // how bright it is itself,
        double bolt_at = 0; // how far beside the middle of the picture,
        int strike = 0;     // and which one: each looks different
        double time = 0;    // in steps
    };
    // Over the whole view, which has the size of the camera's picture. `home` is the camera's place for which the layers are laid out: from
    // there all of them have the size of their pictures.
    void draw(const TiltedCamera& camera, const TiltedCamera& home, const Weather& weather);

    // Where something is now that is so far away and lies there from the middle of the picture, seen from the camera's home.
    static TiltedCamera::Point find(const TiltedCamera& camera, const TiltedCamera& home, double distance, double across, double down);

private:
    struct Layer {
        Area part;
        double distance;   // from the camera
        double row;        // where its lower edge is, from the camera's home, in rows of the picture below its middle
        double shift;      // its first column, in the same way across
        float sharp;       // the row of the picture that is as sharp, from 0 to 1
        Colour own, lit;   // its own colour, and what the moon's light on it looks like
        double hazy;       // how much of it the air hides
        double there = 1;  // how much of it there is
        bool once = false; // it does not go on to both sides
        double broken = 0;  // how far clouds have broken up around the moon, from 0 to 1
    };
    void add_shaders();
    void draw_layer(const Layer& layer);
    void draw_night(const Weather& weather);
    void draw_mist(double distance, double top, double bottom, float much, const Colour& colour);
    void draw_bolt(const Weather& weather);

    Drawing& drawing_;
    Graphics& graphics_;
    const ShaderSet& shaders_;
    int sprite_ = -1;
    int coarse_ = 0;  // the copy
    double unit_ = 1;
    bool is_lit_ = false;
    int night_[2] = {-1, -1}, mist_[2] = {-1, -1}, distant_ = -1, breaking_ = -1;
    // Of the present picture
    const TiltedCamera* camera_ = nullptr;
    const TiltedCamera* home_ = nullptr;
    double time_ = 0, moon_ = 0;
    Colour haze_;
};

}  // namespace beyond
