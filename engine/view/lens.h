// What happens to the finished scene: the focus of a lens, everything that shines in the air, dark corners and grading.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/lighting.h"
#include "view/shader_set.h"

namespace beyond {

class Lens {
public:
    Lens(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void open();  // the canvases
    void close();

    // Keeps the surroundings of this row sharp, from 0 to 1, as well as the middle of the picture. `part` is how much of the way
    // there the lens turns in this picture.
    void focus(double row, double part);

    struct Sources {
        int scene;    // its canvas
        const TiltedCamera& camera;
        const Lighting& lighting;
        int64_t time;
        double blur;  // how strong, from 0 to 1
    };
    // Draws into this part of the room, as the present view shows it.
    void draw(const Sources& from, const Rectangle& to);

private:
    // The scene, blurred in two steps, and from that a much wider blur: of everything, or of what shines together with the rest of the
    // air. They are as large on every screen, so the blur looks the same everywhere.
    enum Canvas { kSoftAcross, kSoft, kWideAcross, kWide, kCanvases };

    void use_air(const Sources& from);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int canvases_[kCanvases] = {};
    double first_ = 0.27, last_ = 0.80;  // the sharp rows
};

}  // namespace beyond
