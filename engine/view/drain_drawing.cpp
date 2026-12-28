#include "view/drain_drawing.h"

#include "view/in_depth.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_tools.h"

namespace beyond {

void draw_storm_drain(Graphics& graphics, const ShaderSet& shaders, const Frame& frame, const RoomModel& room) {
    const InDepth lies(graphics, kLyingOn);
    graphics.set_shader(shaders[ShaderSet::kDrain]);
    const Look look(graphics, shaders, frame);
    look.put_lamps();
    look.put_room(frame.lighting.room(room.index), room.present * room.above);
    look.put_patterns();
    // The day behind the inlets gets brighter with the lightning over the street, and there is none in a dark room. On the way to another hall all of it goes out and dissolves.
    put(graphics, "Pours", {frame.time, frame.lighting.surge(), frame.lighting.room(room.index).open * (1 + 1.4f * frame.lighting.far_flash()), room.rises});
    room.storey.each_pour(frame.camera.leaning().between(static_cast<double>(frame.camera.eye().x)), room.passes, [&](int first, int last) {
        graphics.draw_mesh(room.storey.falls, static_cast<uint32_t>(first), static_cast<uint32_t>(last - first), graphics.plain().texture);
    });
}

}  // namespace beyond
