// Small things that shine in the air of the scene: embers over the flames, dust where light falls, and sparks around something found.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/lighting.h"
#include "view/moment.h"

namespace beyond {

// Draws them on the canvas of the scene, which is the target. `time` counts the pictures.
void draw_sparks(Graphics& graphics, const TiltedCamera& camera, const Lighting& lighting, const Moment& moment, int64_t time);

}  // namespace beyond
