// Draws the lake behind the glass of the temple (lake_panes.h), between the sills behind its arches and the arches themselves.
#pragma once

namespace beyond {

class Graphics;
class ShaderSet;
struct Frame;
struct RoomModel;

void draw_lake(Graphics& graphics, const ShaderSet& shaders, const Frame& frame, const RoomModel& room);

}  // namespace beyond
