#include "view/mirror.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/figure_page.h"
#include "view/plants.h"
#include "view/shader_tools.h"
#include "view/thinning.h"

namespace beyond {

namespace {
constexpr float kLeast = 0.2f;   // of what has faded (body_shaders.h knows it, too)
constexpr double kTallest = 120;  // that anything rises over the floors around the player
}  // namespace

void Mirror::open(Quality quality, int wide, int high, int height, bool in_depth) {
    close();
    if (quality == Quality::kSmallest) return;
    constexpr int kFinest = 2;  // what is seen in water is never sharp
    has_floors_ = is_full(quality);
    const int density = has_floors_ ? std::clamp((height + high) / (2 * high), 1, kFinest) : 1;
    width_ = wide * density;
    height_ = high * density;
    canvas_ = has_floors_ ? graphics_.add_surface(2 * width_, 2 * height_) : graphics_.add_surface(width_, height_);
    graphics_.set_fleeting(canvas_);
    has_depths_ = in_depth && graphics_.add_depth(canvas_) > 0;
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

// Rain, a wet ground and polished stone are everywhere in a room. The rest lies where its tiles say, or free in it (water.h).
bool Mirror::finds_water(const Frame& frame) {
    is_around_ = frame.camera.is_around();
    if (!is_around_ || !has_floors_) return true;
    const TiltedCamera::Way eye = frame.camera.eye();
    sight_.begin(eye);
    north_ = eye.y, south_ = eye.y;
    const double further = 1 + kTallest / std::max<double>(eye.z, 1);
    const bool is_wet = frame.lighting.rain() || frame.lighting.is_wet();
    const auto add = [&](const Rectangle& water) {
        if (!frame.camera.sees(water, kLowerFloor, 0)) return;
        sight_.add(water);
        north_ = std::min(north_, eye.y + (water.top - eye.y) * further);
        south_ = std::max(south_, eye.y + (water.bottom - eye.y) * further);
    };
    rooms_.each([&](const RoomModel& room) {
        const auto is_free = [&](bool upper) { return water_.liquid_of(room, upper) != room.liquids[upper ? 1 : 0]; };
        if (is_wet || frame.lighting.room(room.index).mood.polish > 0 || is_free(false) || is_free(true)) {
            add({static_cast<float>(room.left), static_cast<float>(room.top), static_cast<float>(room.right), static_cast<float>(room.bottom)});
        } else {
            for (const Rectangle& water : room.waters) add(water);
        }
    });
    return !sight_.is_empty();
}

bool Mirror::shows(const Rectangle& thing) const { return !is_around_ || sight_.shows(thing, kTallest); }

// Most of the houses and trees of a room that has some water before the eye are nowhere in it.
void Mirror::find_hidden(const RoomModel& room) {
    constexpr uint32_t kWorth = 192;  // quads, which take about as long as another call
    constexpr float kSways = 12;      // so far something reaches beyond its box, in the wind
    if (shown_ == hidden_.size()) hidden_.emplace_back();
    Hidden& hidden = hidden_[shown_++];
    hidden.room = &room;
    hidden.quads.clear();
    const auto take = [&](const Props::Whole& whole) {
        for (uint32_t i = whole.first; i < whole.first + whole.count; i++) hidden.quads.add(room.props.quads[i].first, room.props.quads[i].count);
    };
    for (const Props::Whole& whole : room.props.wholes) {
        const Rectangle& place = whole.place;
        if (!sight_.shows({place.left - kSways, place.top - kSways, place.right + kSways, place.bottom + kSways}, static_cast<double>(whole.high + kSways))) take(whole);
    }
    hidden.quads.join();
    hidden.quads.only_from(kWorth);
    for (size_t i = 0; thinning_ && i < room.props.wholes.size(); i++) {
        if (thinning_->is_gone(room, i)) take(room.props.wholes[i]);
    }
    hidden.quads.join();
}

void Mirror::draw(const Frame& frame, const Thinning* thinning) {
    thinning_ = thinning;
    // What stands at the edge of a room hangs over that.
    shown_ = 0;
    const RoomModels::Watched watched(rooms_, frame.camera, [&](const RoomModel& room) {
        constexpr float kBeside = 24;
        if (!shows({static_cast<float>(room.left) - kBeside, static_cast<float>(room.top) - kBeside, static_cast<float>(room.right) + kBeside, static_cast<float>(room.bottom) + kBeside})) return false;
        find_hidden(room);
        return true;
    });
    constexpr float kHigh = 34;
    fades_ = frame.lighting.wet() > 0 ? 0 : 1 / kHigh;
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    if (has_depths_) graphics_.clear_depth();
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
        if (has_depths_) graphics_.set_depth(Graphics::kTested | Graphics::kHiding);
        draw_floor(frame, upper);
        graphics_.set_view(0, 0, static_cast<float>(frame.camera.width()), static_cast<float>(frame.camera.height()), {upper ? width_ : 0, height_, width_, height_});
        draw_walls(frame, upper);
        graphics_.set_depth(0);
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
    const int level = upper ? kLevelUpper : kLevelLower;
    if (!has_depths_) {
        each_from_the_back(frame.stands, level, RoomModels::kEvery, [&](double from, double to) { draw_scenery(frame, upper, from, to); }, [&](const Stand& stand) { draw_stand(frame, upper, stand); });
        return;
    }
    // Figures come after all bodies: around them their cards are clear, and would hide there what lies behind them.
    draw_scenery(frame, upper, -HUGE_VAL, HUGE_VAL);
    for (const bool are_bodies : {true, false}) {
        if (!are_bodies) graphics_.set_depth(Graphics::kTested);
        each_from_the_back(frame.stands, level, RoomModels::kEvery, [](double, double) {}, [&](const Stand& stand) {
            if (are_bodies == (stand.form != nullptr)) draw_stand(frame, upper, stand);
        });
    }
}

void Mirror::draw_stand(const Frame& frame, bool upper, const Stand& stand) {
    // Normally a raised figure stands on something solid. A dancer jumping over the glass still has a reflection, as far below as he is above.
    if (stand.raised && !(stand.type->hero && frame.lighting.room_at(stand.middle, stand.spot.y).is_arcade)) return;
    if (stand.inside >= Stand::kDeepInside || stand.type->kind != ThingType::kStanding || stand.blinks || !is_seen(frame, stand)) return;
    if (thinning_ && thinning_->is_gone(stand)) return;
    if (stand.form) {
        draw_body(frame, upper, stand);
        return;
    }
    Spot reflected = stand.spot;
    if (stand.raised) reflected.z = -reflected.z;
    look_at(frame.camera, frame.camera.mirrored(reflected, stand.middle, -stand.wading.deep));
    if (stand.figure.cell.width == 0) {
        graphics_.draw_recording(stand.drawing, {});
        return;
    }
    graphics_.set_blend_factors(2, 6, 2, 6);
    draw_figure(frame, stand);
    graphics_.set_blend_mode(0);
}

// Nearly everything in the hall of the arcade stands on its carpet. Only the stones around the stage show something.
bool Mirror::is_seen(const Frame& frame, const Stand& stand) const {
    constexpr double kFarthest = 40, kFigure = 8;  // from its foot to the end of its picture there, and half as wide as a figure is
    if (is_around_) {
        const double beside = stand.form ? std::max(stand.form->width, stand.form->height) : 2 * kFigure;
        if (!shows({static_cast<float>(stand.middle - beside), static_cast<float>(stand.spot.y - beside), static_cast<float>(stand.middle + beside), static_cast<float>(stand.spot.y + beside)})) return false;
    }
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
    Rectangle place = FigurePage::place_of(stand), part = frame.figures.part_of(stand);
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
    from = std::max(from, is_around_ ? north_ - Props::kDeepest : frame.camera.north() - 32 - Props::kDeepest);
    to = std::min(to, is_around_ ? south_ + Props::kDeepest : frame.camera.south());
    for (const Props::Kind kind : {Props::kPlants, Props::kBodies, Props::kShades}) {
        if (from >= to || !rooms_.has_props(group, RoomModels::kEvery, from, to, kind)) continue;
        use(frame, upper, shader_of(kind));
        rooms_.each_props(group, RoomModels::kEvery, from, to, [&](const RoomModel& room, const Props::Range& range) {
            Look(graphics_, shaders_, frame).put_room(frame.lighting.room(room.index), room.present);
            // Polished stone shows whoever stands there, and scenery only as a guess.
            put(graphics_, "Fades", room.ground[upper].carries.things > 0 ? 1.5f * fades_ : fades_);
            const auto draw = [&](uint32_t first, uint32_t count) { graphics_.draw_mesh(room.props_mesh, first, count, frame.flat); };
            const auto last = hidden_.begin() + static_cast<ptrdiff_t>(shown_);
            const auto hidden = std::find_if(hidden_.begin(), last, [&](const Hidden& one) { return one.room == &room; });
            if (hidden == last) draw(range.first, range.count);
            else hidden->quads.each_other(range.first, range.count, draw);
        }, kind);
        end();
    }
}

// The walls at water and at a floor that carries light. What they look like is read from the picture before this one, which has all that hangs and burns on them.
void Mirror::draw_walls(const Frame& frame, bool upper) {
    if (!frame.last || !shaders_.has(ShaderSet::kWallMirrored)) return;
    constexpr double kAbove = 96, kBelow = 32;
    const double north = std::max(frame.camera.north(), is_around_ ? north_ : -HUGE_VAL), south = std::min(frame.camera.south(), is_around_ ? south_ : HUGE_VAL);
    constexpr float kHigh = 44;  // so far up polished stone shows something of them
    bool begun = false;
    for (int pass = upper ? Relief::kUpperRim : Relief::kLowerRim; pass <= Relief::kHigher; pass++) {
        rooms_.each_part(static_cast<Relief::Pass>(pass), north - kAbove, south + kBelow, [&](const RoomModel& room, const Relief::Part& part) {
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
    look.put_lean(shader == ShaderSet::kPlantMirrored && AllAround::is_on());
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
