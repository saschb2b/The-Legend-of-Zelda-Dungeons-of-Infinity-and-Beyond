// Draws the water that the storm brings into the upper storey of the sewers (storm_drain.h), between what stands behind its channel and the kerb before that.
#pragma once

namespace beyond {

class Graphics;
class ShaderSet;
struct Frame;
struct RoomModel;

void draw_storm_drain(Graphics& graphics, const ShaderSet& shaders, const Frame& frame, const RoomModel& room);

}  // namespace beyond
