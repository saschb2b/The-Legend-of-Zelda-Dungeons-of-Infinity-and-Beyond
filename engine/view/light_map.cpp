#include "view/light_map.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"
#include "view/water.h"

namespace beyond {

void LightMap::open(Quality quality, const Size& size) {
    close();
    if (is_full(quality)) return;
    coarse_ = quality == Quality::kSmallest ? 4 : 1;
    fit(size);
}

void LightMap::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
    size_ = {0, 0};
}

// It is as tall as that of the shadows, which has more below the floors at times (Shadows::fit_past). So a place is the same on both.
void LightMap::fit(const Size& size) {
    if (size.width == size_.width && size.height == size_.height) return;
    if (canvas_) graphics_.remove_texture(canvas_);
    size_ = size;
    canvas_ = graphics_.add_surface(size.width / coarse_, size.height / coarse_);
    graphics_.set_fleeting(canvas_);
}

void LightMap::draw(const Frame& frame, const Shadows& shadows, const Water& water) {
    fit(shadows.size());
    graphics_.set_target(canvas_);
    graphics_.clear(0x00606060);
    graphics_.set_blending(false);
    const RoomModels::Watched watched(rooms_, frame.camera);
    FloorPair::each(frame.atlas, [&](bool upper) {
        FloorPair::use(graphics_, frame.atlas, upper, coarse_);
        if (frame.camera.is_around()) clip(frame, upper);
        else frame.atlas.clip_sides(graphics_);
        if (coarse_ > 1) draw_coarse(frame, upper, shadows, water);
        else draw_floor(frame, upper, shadows, water);
    });
    graphics_.set_clip({});
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

// An eye behind the player sees a part of the floor. What is level can lie a little higher than that.
void LightMap::clip(const Frame& frame, bool upper) {
    constexpr float kMore = 24;
    const int wide = frame.atlas.light.width / coarse_, high = frame.atlas.light.height / coarse_;
    graphics_.set_clip(FloorPair::seen(frame.camera, frame.atlas.above, {upper ? (frame.atlas.floors() - 1) * wide : 0, 0, wide, high}, kMore));
}

// What these keep from the lamps, and what the floors throw back.
void LightMap::put_walls(const Shadows& shadows, bool upper) {
    if (!shadows.has_walls()) return;
    put_texture(graphics_, "Kept", shadows.lamp_shade().canvas(), Graphics::kFiltered);
    put_texture(graphics_, "Thrown", shadows.thrown().canvas(), Graphics::kFiltered);
    put(graphics_, "OnKept", shadows.lamp_shade().mapping(upper).numbers);
    put(graphics_, "OnThrown", shadows.thrown().mapping(upper).numbers);
}

// Where the liquids of a floor are. One that lies free on it shows the lamps, or covers all that is below it.
void LightMap::put_water(const Water& water, bool upper) {
    put_texture(graphics_, "Water", water.canvas(), Graphics::kFiltered);
    put(graphics_, "OnWater", water.mapping(upper ? Water::kOnUpper : Water::kOnLower).numbers);
}

void LightMap::put_covered(const Water& water, const RoomModel& room, bool upper) {
    const bool is_thick = water.look_in(room, upper).ground[3] < 0;
    put(graphics_, "Covered", is_thick ? 1.0f : room.pools[upper].texture ? -1.0f : 0.0f);
}

void LightMap::draw_floor(const Frame& frame, bool upper, const Shadows& shadows, const Water& water) {
    const Look look(graphics_, shaders_, frame);
    graphics_.set_shader(shaders_[ShaderSet::kReliefLight]);
    look.put_lamps(upper ? Lamps::kUpper : Lamps::kLower);
    look.put_matter();
    look.put_wind();
    look.put_patterns();
    look.put_flat(upper ? Atlas::kUpper : Atlas::kLower, {});
    put(graphics_, "OnFloor", shadows.mapping(frame.atlas, upper).numbers);
    put(graphics_, "Low", static_cast<float>(frame.camera.low()));
    put_texture(graphics_, "Shadow", shadows.canvas(), Graphics::kFiltered);
    put_water(water, upper);
    put_walls(shadows, upper);
    // What stands beyond the last row of the floor hardly has its light. The rims come first, as in the scene.
    constexpr double kBeyond = 96;
    const double last = std::min<double>(frame.atlas.above.bottom, frame.camera.floor() + kBeyond);
    for (int pass = upper ? Relief::kUpperRim : Relief::kLowerRim; pass <= (upper ? Relief::kUpper : Relief::kLower); pass++) {
        rooms_.each_part(static_cast<Relief::Pass>(pass), frame.atlas.above.top, last,
                         [&](const RoomModel& room, const Relief::Part& part) {
                             if (part.layer != Relief::kLevel) return;
                             const Lighting::Room& light = frame.lighting.room(room.index);
                             look.put_room(light, room.present);
                             look.put_pictures(light, upper ? 0 : kLowerFloor);
                             look.put_ways(room);
                             look.put_polish(room, upper);
                             put_covered(water, room, upper);
                             put(graphics_, "HasTrodden", part.has_trodden ? 1.0f : 0.0f);
                             graphics_.draw_mesh(room.relief_mesh, part.first, part.count, frame.flat);
                         });
    }
}

// All of a room, whatever is there: between its points nothing must be missing.
void LightMap::draw_coarse(const Frame& frame, bool upper, const Shadows& shadows, const Water& water) {
    const Look look(graphics_, shaders_, frame);
    const Rectangle& seen = frame.atlas.above;
    if (!upper && !rooms_.has_part(Relief::kLowerRim, seen.top, seen.bottom) && !rooms_.has_part(Relief::kLower, seen.top, seen.bottom)) return;
    graphics_.set_shader(shaders_[ShaderSet::kFloorLight]);
    look.put_lamps(upper ? Lamps::kUpper : Lamps::kLower);
    look.put_night();
    put_water(water, upper);
    put_walls(shadows, upper);
    put(graphics_, "Floor", upper ? 0 : kLowerFloor);
    put(graphics_, "Low", static_cast<float>(frame.camera.low()));
    const auto needs_light = [upper](const RoomModel& room) {
        if (!upper) return true;
        // In Low blades have their own light. A road needs no upper canvas unless a tile or a fairy pool reads it.
        const bool road = !room.around && room.coarse && room.floor == 6 && room.relief.meadow && !room.fairy_pool.picture;
        const bool tall = room.relief.tall && !room.meadow_mesh && room.props.plants == kNoPlants;
        if (!road && !tall) return true;
        return std::any_of(room.relief.parts.begin(), room.relief.parts.end(), [road](const Relief::Part& part) {
            return part.layer == Relief::kLevel && part.pass > Relief::kLower && (!road || part.count > 0);
        });
    };
    const auto draw = [&](const RoomModel& room) {
        // Around the floor of the title the land goes on (valley.h). In the temple a floor may be only a small
        // part of the room, or missing altogether (trim_floors).
        Rectangle area = frame.camera.is_low() ? seen : room.with_land();
        if (!frame.camera.is_low() && !frame.camera.is_around()) {
            constexpr double kMargin = 48;
            area = {std::max(area.left, static_cast<float>(frame.camera.first_column(kMargin))),
                    std::max(area.top, static_cast<float>(frame.camera.north() - kMargin)),
                    std::min(area.right, static_cast<float>(frame.camera.last_column(kMargin))),
                    std::min(area.bottom, static_cast<float>(frame.camera.south() + kMargin))};
            if (area.right <= area.left || area.bottom <= area.top) return;
        }
        if (!room.around && room.hall && room.hall->windows == RoomWindow::kLake) {
            const Rectangle& lit = room.lit_floor[upper];
            area = {std::max(area.left, lit.left), std::max(area.top, lit.top), std::min(area.right, lit.right), std::min(area.bottom, lit.bottom)};
            if (area.right <= area.left || area.bottom <= area.top) return;
        }
        look.put_room(frame.lighting.room(room.index), room.present);
        look.put_polish(room, upper);
        put_covered(water, room, upper);
        put_picture(graphics_, graphics_.plain().texture, area);
    };
    if (frame.camera.is_low()) {
        bool any_trimmed = false;
        const RoomModel* last = nullptr;
        rooms_.each([&](const RoomModel& room) {
            any_trimmed = any_trimmed || (!room.around && room.hall && room.hall->windows == RoomWindow::kLake);
            // A room with no upper light must not hide the last one that uses it.
            if (needs_light(room)) last = &room;
        });
        if (!any_trimmed) {
            if (last) draw(*last);
            return;
        }
    }
    rooms_.each([&](const RoomModel& room) {
        if (needs_light(room)) draw(room);
    });
}

}  // namespace beyond
