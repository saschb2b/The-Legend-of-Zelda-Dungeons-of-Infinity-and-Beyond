// What the shaders of floors and water have to know of the sky over the village (hour_shaders.h).
#pragma once

#include "draw/graphics.h"
#include "view/lighting.h"
#include "view/rooms.h"
#include "view/water.h"

namespace beyond {

// The shader is set already. At noon, and in every other room, water shows nothing of all that.
void put_sky(Graphics& graphics, const Lighting& lighting, const RoomModel& room);
// Less of the light that water seems to have by itself is left when it gets dark, and least of its blue.
Colour water_at_hour(const Lighting& lighting, const RoomModel& room);

}  // namespace beyond
