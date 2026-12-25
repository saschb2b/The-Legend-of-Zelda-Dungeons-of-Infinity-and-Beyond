// Draws what fireworks.h works out, one burst or the rocket before it at a time: soft lines and dots that only add their light to what is there, with
// the shader of rain. The sky over the castle, the water that shows it upside down and the air over the village have the same.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/fireworks.h"
#include "view/shader_set.h"

namespace beyond {

class RoomModels;
class TiltedCamera;
struct Frame;

class FireworksDrawing {
public:
    FireworksDrawing(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // Where a picture shows it, in the coordinates in which is drawn now.
    struct View {
        float x = 0, y = 0;     // its middle
        float radius = 0;
        float up = -1;          // how far down what is one radius higher lies. 1 in water
        float pixel = 1;        // how large one of the canvas is
        float bright = 1;
        float halo = 0;         // how much light hangs in the air around it
        float bold = 1;         // how much larger the sparks are
        bool is_plain = false;  // with fewer sparks, for weak chips
        float rises = 0;        // so many radii below its middle its rocket starts. 0: far below the picture
        // Of one that is seen from above. Then the first two and `z` are its middle in the room, and what flies towards the eye is larger.
        const TiltedCamera* camera = nullptr;
        float z = 0, ground = 0;             // over the upper floor, and how high the land is
        const RoomModels* water = nullptr;   // if there is one, nothing is drawn but on its water
        float clear_x = -1000, clear_y = 0;  // around this place of the picture it is faint: somebody walks there
    };
    // `lies_over` is for a canvas of which something else is made: there it covers a little of what is behind it.
    void begin(bool lies_over = false);
    void draw(const Fireworks::Burst& burst, const View& view);
    void end();

    // All that open over the village (over_roofs.h), in the picture itself, in that of what it mirrors, or, where nothing mirrors, on its water.
    enum Where { kInAir, kInMirror, kOnWater };
    void draw_over_roofs(const Frame& frame, Where where, const RoomModels& rooms, bool is_plain);

private:
    struct Point {
        float x = 0, y = 0;
        float size = 1;   // how large something is there, and
        float shown = 1;  // how much of its light one sees
    };
    Point point_of(const Fireworks::Place& place);
    Point point_from_above(const Fireworks::Place& place);
    // Whether one sees water at a place of the room. To ask for that takes long, so around each of them it is kept, for parts of so many pixels.
    struct Known {
        int number = -1;
        float left = 0, top = 0;
        std::array<int8_t, 1600> parts{};  // 0 for what nobody has asked for yet
    };
    static constexpr int kPart = 4, kAcross = 40;
    bool is_water(float x, float y);
    void draw_rocket(const Fireworks::Burst& burst);
    void add_dot(const Point& at, float radius, const Colour& colour, float strength);
    void add_star(const Point& at, float radius, const Colour& colour, float strength);
    struct End {
        Point at;
        float wide = 0;  // half of it
        float strength = 0;
    };
    void add_line(const End& from, const End& to, const Colour& colour);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    Graphics::Plain plain_{};
    View view_;  // of what is drawn now,
    bool is_flat_ = false;  // which can be a sign that faces everybody
    std::vector<Known> known_;
    int number_ = -1;       // of what is drawn now
};

}  // namespace beyond
