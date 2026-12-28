#include "view/lake_drawing.h"

#include "view/lake_life.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_tools.h"

namespace beyond {

void draw_lake(Graphics& graphics, const ShaderSet& shaders, const Frame& frame, const RoomModel& room) {
    const Lighting::Room& light = frame.lighting.room(room.index);
    graphics.set_shader(shaders[light.open == 0 ? ShaderSet::kSilt : ShaderSet::kLake]);
    const Look look(graphics, shaders, frame);
    look.put_lamps();
    look.put_room(light, room.present);
    look.put_patterns();
    put(graphics, "Lake", {frame.time, light.open, room.present * room.above * room.rises, frame.lighting.is_lair(room.index) ? 0.0f : 1.0f});
    // The large one, if it is there
    const StoreyMoment& moment = frame.lighting.moment();
    const LakeLife::Behind large = moment.where() == room.index ? LakeLife::behind(room.storey, moment.times(), static_cast<double>(moment.picture_age())) : LakeLife::Behind();
    const float way = large.side == WallFrame::kWest ? -large.way : large.way;  // as one sees that wall
    put(graphics, "Large", {static_cast<float>(large.side == WallFrame::kWest ? -large.along : large.along), way * moment.there(), static_cast<float>(LakeLife::kHigh), large.bend});
    put(graphics, "LargeAt", large.way == 0 ? -1 : static_cast<float>(large.side));
    room.storey.each_pour(static_cast<double>(frame.camera.eye().x), room.passes, [&](int first, int last) {
        graphics.draw_mesh(room.storey.falls, static_cast<uint32_t>(first), static_cast<uint32_t>(last - first), graphics.plain().texture);
    });
}

}  // namespace beyond
