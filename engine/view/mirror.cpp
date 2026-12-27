#include "view/mirror.h"

#include <algorithm>
#include <cmath>

#include "view/figure_page.h"
#include "view/plants.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr float kLeast = 0.2f;  // of what has faded (body_shaders.h knows it, too)
}  // namespace

void Mirror::open(Quality quality, const TiltedCamera& camera, int height) {
    close();
    if (quality == Quality::kSmallest) return;
    constexpr int kFinest = 2;  // what is seen in water is never sharp
    const int wide = static_cast<int>(std::lround(camera.width())), high = static_cast<int>(std::lround(camera.height()));
    has_floors_ = is_full(quality);
    const int density = has_floors_ ? std::clamp((height + high) / (2 * high), 1, kFinest) : 1;
    width_ = wide * density;
    height_ = high * density;
    canvas_ = has_floors_ ? graphics_.add_surface(2 * width_, 2 * height_) : graphics_.add_surface(width_, height_);
    graphics_.set_fleeting(canvas_);
}

void Mirror::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

void Mirror::look_at(const TiltedCamera& camera, const Matrix& view) {
    graphics_.set_matrix(Graphics::kView, view);
    graphics_.set_matrix(Graphics::kProjection, camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
}

void Mirror::draw(const Frame& frame) {
    constexpr float kHigh = 34;
    fades_ = frame.lighting.wet() > 0 ? 0 : 1 / kHigh;
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    for (const bool upper : {false, true}) {
        if (!upper && !has_floors_) continue;
        graphics_.set_view(0, 0, static_cast<float>(frame.camera.width()), static_cast<float>(frame.camera.height()),
                           {upper && has_floors_ ? width_ : 0, 0, width_, height_});
        castle_.draw(frame, shaders_.noise());
        if (!has_floors_) continue;
        if (!frame.lighting.over_roofs().is_empty()) {
            sparks_.draw_over_roofs(frame, FireworksDrawing::kInMirror, rooms_, true);
            graphics_.set_blend_mode(0);
        }
        draw_floor(frame, upper);
        graphics_.set_view(0, 0, static_cast<float>(frame.camera.width()), static_cast<float>(frame.camera.height()), {upper ? width_ : 0, height_, width_, height_});
        draw_walls(frame, upper);
    }
    graphics_.reset_target();
}

void Mirror::leave() {
    if (!canvas_) return;
    if (!graphics_.is_blank(canvas_)) return graphics_.let_go(canvas_);  // no floor shows anything of it
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.reset_target();
}

void Mirror::draw_floor(const Frame& frame, bool upper) {
    draw_meadow(frame, upper);
    each_from_the_back(frame.stands, upper ? kLevelUpper : kLevelLower, RoomModels::kEvery,
                       [&](double from, double to) { draw_scenery(frame, upper, from, to); },
                       [&](const Stand& stand) {
                           if (stand.raised || stand.inside >= Stand::kDeepInside || stand.type->kind != ThingType::kStanding || stand.blinks || !is_seen(frame, stand)) return;
                           if (stand.form) {
                               draw_body(frame, upper, stand);
                               return;
                           }
                           look_at(frame.camera, frame.camera.mirrored(stand.spot, -stand.wading.deep));
                           if (stand.figure.cell.width == 0) {
                               graphics_.draw_recording(stand.drawing, {});
                               return;
                           }
                           graphics_.set_blend_factors(2, 6, 2, 6);
                           draw_figure(frame, stand);
                           graphics_.set_blend_mode(0);
                       });
}

// Nearly everything in the hall of the arcade stands on its carpet. Only the stones around the stage show something.
bool Mirror::is_seen(const Frame& frame, const Stand& stand) const {
    constexpr double kFarthest = 40, kFigure = 8;  // from its foot to the end of its picture there, and half as wide as a figure is
    if (!frame.lighting.room_at(stand.middle, stand.spot.y).is_arcade) return true;
    const double half = stand.form ? stand.form->width / 2.0 : kFigure;
    for (double down = kTile / 2.0; down < kFarthest; down += kTile) {
        for (const double across : {-half, 0.0, half}) {
            const Matter::Kind below = rooms_.matter_at(stand.middle + across, stand.spot.foot + down, stand.low);
            if (below == Matter::kMarble || below == Matter::kGlass) return true;
        }
    }
    return false;
}

// Of who stands in water it is what looks out of it.
void Mirror::draw_figure(const Frame& frame, const Stand& stand) {
    Rectangle place = FigurePage::place_of(stand), part = FigurePage::part_of(stand);
    const float surface = static_cast<float>(stand.spot.foot - stand.wading.deep);
    if (stand.wading.deep > 0 && place.bottom > surface) {
        part.bottom -= (part.bottom - part.top) * (place.bottom - surface) / (place.bottom - place.top);
        place.bottom = surface;
    }
    const auto much = [&](float y) {
        const float high = std::max(static_cast<float>(stand.spot.foot) - y, 0.0f);
        return 0x01010101u * static_cast<uint32_t>(std::lround(255 * std::max(1 - high * fades_, kLeast)));
    };
    Vertex* const corner = graphics_.quads(1, frame.figures.colours());
    corner[0] = {place.left, place.top, much(place.top), part.left, part.top};
    corner[1] = {place.right, place.top, much(place.top), part.right, part.top};
    corner[2] = {place.right, place.bottom, much(place.bottom), part.right, part.bottom};
    corner[3] = {place.left, place.bottom, much(place.bottom), part.left, part.bottom};
}

void Mirror::draw_scenery(const Frame& frame, bool upper, double from, double to) {
    const Props::Group group = upper ? Props::kOnUpper : Props::kOnLower;
    from = std::max(from, frame.camera.north() - 32 - Props::kDeepest);
    to = std::min(to, frame.camera.south());
    for (const Props::Kind kind : {Props::kPlants, Props::kBodies}) {
        if (from >= to || !rooms_.has_props(group, RoomModels::kEvery, from, to, kind)) continue;
        use(frame, upper, shader_of(kind));
        rooms_.each_props(group, RoomModels::kEvery, from, to, [&](const RoomModel& room, const Props::Range& range) {
            Look(graphics_, shaders_, frame).put_room(frame.lighting.room(room.index), room.present);
            // Polished stone shows whoever stands there, and scenery only as a guess.
            put(graphics_, "Fades", room.ground[upper].carries.things > 0 ? 1.5f * fades_ : fades_);
            graphics_.draw_mesh(room.props_mesh, range.first, range.count, frame.flat);
        }, kind);
        end();
    }
}

// The walls at water and at a floor that carries light. What they look like is read from the picture before this one, which has all that hangs and burns on them.
void Mirror::draw_walls(const Frame& frame, bool upper) {
    if (!frame.last || !shaders_.has(ShaderSet::kWallMirrored)) return;
    constexpr double kAbove = 96, kBelow = 32;
    constexpr float kHigh = 44;  // so far up polished stone shows something of them
    bool begun = false;
    for (int pass = upper ? Relief::kUpperRim : Relief::kLowerRim; pass <= Relief::kHigher; pass++) {
        rooms_.each_part(static_cast<Relief::Pass>(pass), frame.camera.north() - kAbove, frame.camera.south() + kBelow, [&](const RoomModel& room, const Relief::Part& part) {
            const bool is_wet = water_.liquid_of(room, upper) != Liquid::kNone;
            if (part.layer == Relief::kLevel || (upper && part.layer == Relief::kUnder) || !(is_wet || room.ground[upper].carries.things > 0)) return;
            if (!begun) {
                look_at(frame.camera, frame.camera.ground());
                graphics_.set_filter(true);
                graphics_.set_blend_factors(2, 6, 2, 6);
                graphics_.set_shader(shaders_[ShaderSet::kWallMirrored]);
                put(graphics_, "Floor", upper ? 0 : kLowerFloor);
                const TiltedCamera::Way eye = frame.camera.eye();
                put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
                begun = true;
            }
            put(graphics_, "Fades", is_wet ? 0.0f : 1 / kHigh);
            graphics_.draw_mesh(room.relief_mesh, part.first, part.count, frame.last);
        });
    }
    if (begun) end();
}

// Blades on the rims of puddles. They hang down behind everybody.
void Mirror::draw_meadow(const Frame& frame, bool upper) {
    constexpr double kBeside = 16;
    bool begun = false;
    rooms_.each_meadow(upper ? Meadow::kOnUpper : Meadow::kOnLower, RoomModels::kEvery, frame.camera.north() - kBeside, frame.camera.south(),
                       [&](const RoomModel& room, const Props::Range& range) {
                           if (!begun) use(frame, upper, ShaderSet::kMeadowMirrored);
                           begun = true;
                           put(graphics_, "Rain", frame.lighting.room(room.index).rain ? 1.0f : 0.0f);
                           graphics_.draw_mesh(room.meadow_mesh, range.first, range.count, frame.flat);
                       });
    if (begun) end();
}

void Mirror::draw_body(const Frame& frame, bool upper, const Stand& stand) {
    if (stand.cell.width == 0) return;
    use(frame, upper, shader_of(frame.bodies.grows(stand) ? Props::kPlants : Props::kBodies));
    put(graphics_, "Shaded", {0, Look(graphics_, shaders_, frame).hidden(stand)});
    frame.bodies.draw(stand, frame.camera, frame.flat, SolidThings::kMirrored);
    end();
}

void Mirror::use(const Frame& frame, bool upper, ShaderSet::Kind shader) {
    const Look look(graphics_, shaders_, frame);
    look_at(frame.camera, frame.camera.ground());
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 6, 2, 6);
    graphics_.set_shader(shaders_[shader]);
    look.put_plants();
    look.put_scenery();
    look.put_patches();
    look.put_wind();
    look.put_steps();
    look.put_lean();
    put(graphics_, "Floor", upper ? 0 : kLowerFloor);
    put(graphics_, "Fades", fades_);
    put(graphics_, "Capped", frame.lighting.snows() ? static_cast<float>(kWhiteColours) : -1.0f);
}

void Mirror::end() {
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blend_mode(0);
}

}  // namespace beyond
