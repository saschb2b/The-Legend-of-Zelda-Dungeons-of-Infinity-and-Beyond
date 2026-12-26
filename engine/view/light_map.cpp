#include "view/light_map.h"

#include "view/shader_tools.h"
#include "view/water.h"

namespace beyond {

void LightMap::open(Quality quality, const Size& size) {
    if (is_full(quality)) return;
    coarse_ = quality == Quality::kSmallest ? 4 : 1;
    canvas_ = graphics_.add_surface(size.width / coarse_, size.height / coarse_);
    graphics_.set_fleeting(canvas_);
}

void LightMap::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

void LightMap::draw(const Frame& frame, const Shadows& shadows, const Water& water) {
    graphics_.set_target(canvas_);
    graphics_.clear(0x00606060);
    graphics_.set_blending(false);
    FloorPair::each(frame.atlas, [&](bool upper) {
        FloorPair::use(graphics_, frame.atlas, upper, coarse_);
        if (coarse_ > 1) draw_coarse(frame, upper, shadows);
        else draw_floor(frame, upper, shadows, water);
    });
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

// What these keep from the lamps, and what the floors throw back.
void LightMap::put_walls(const Shadows& shadows, bool upper) {
    if (!shadows.has_walls()) return;
    put_texture(graphics_, "Kept", shadows.lamp_shade().canvas(), Graphics::kFiltered);
    put_texture(graphics_, "Thrown", shadows.thrown().canvas(), Graphics::kFiltered);
    put(graphics_, "OnKept", shadows.lamp_shade().mapping(upper).numbers);
    put(graphics_, "OnThrown", shadows.thrown().mapping(upper).numbers);
}

void LightMap::draw_floor(const Frame& frame, bool upper, const Shadows& shadows, const Water& water) {
    const Look look(graphics_, shaders_, frame);
    graphics_.set_shader(shaders_[ShaderSet::kReliefLight]);
    look.put_lamps();
    look.put_matter();
    look.put_wind();
    look.put_patterns();
    look.put_flat(upper ? Atlas::kUpper : Atlas::kLower, {});
    put(graphics_, "OnFloor", FloorPair::mapping(frame.atlas, upper).numbers);
    put(graphics_, "Low", static_cast<float>(frame.camera.low()));
    put_texture(graphics_, "Shadow", shadows.canvas(), Graphics::kFiltered);
    put_texture(graphics_, "Water", water.canvas(), Graphics::kFiltered);
    put(graphics_, "OnWater", water.mapping(upper ? Water::kOnUpper : Water::kOnLower).numbers);
    put_walls(shadows, upper);
    // What stands beyond the last row of the floor hardly has its light. The rims come first, as in the scene.
    constexpr double kBeyond = 96;
    const double last = std::min<double>(frame.atlas.above.bottom, frame.camera.floor() + kBeyond);
    for (int pass = upper ? Relief::kUpperRim : Relief::kLowerRim; pass <= (upper ? Relief::kUpper : Relief::kLower); pass++) {
        rooms_.each_part(static_cast<Relief::Pass>(pass), frame.atlas.above.top, last,
                         [&](const RoomModel& room, const Relief::Part& part) {
                             if (part.layer != Relief::kLevel) return;
                             look.put_room(frame.lighting.room(room.index), room.present);
                             look.put_ways(room);
                             put(graphics_, "Covered", water.look_in(room, upper).ground[3] < 0 ? 1.0f : 0.0f);
                             graphics_.draw_mesh(room.relief_mesh, part.first, part.count, frame.flat);
                         });
    }
}

// All of a room, whatever is there: between its points nothing must be missing.
void LightMap::draw_coarse(const Frame& frame, bool upper, const Shadows& shadows) {
    const Look look(graphics_, shaders_, frame);
    const Rectangle& seen = frame.atlas.above;
    if (!upper && !rooms_.has_part(Relief::kLowerRim, seen.top, seen.bottom) && !rooms_.has_part(Relief::kLower, seen.top, seen.bottom)) return;
    graphics_.set_shader(shaders_[ShaderSet::kFloorLight]);
    look.put_lamps();
    look.put_night();
    put_walls(shadows, upper);
    put(graphics_, "Floor", upper ? 0 : kLowerFloor);
    put(graphics_, "Low", static_cast<float>(frame.camera.low()));
    rooms_.each([&](const RoomModel& room) {
        look.put_room(frame.lighting.room(room.index), room.present);
        // Around the floor of the title the land goes on (valley.h).
        put_picture(graphics_, graphics_.plain().texture, frame.camera.is_low() ? seen : Rectangle{static_cast<float>(room.left), static_cast<float>(room.top),
                                                                                                    static_cast<float>(room.right), static_cast<float>(room.bottom)});
    });
}

}  // namespace beyond
