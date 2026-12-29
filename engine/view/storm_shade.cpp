#include "view/storm_shade.h"

#include <algorithm>
#include <cmath>

#include "view/figure_page.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

// What flies above a floor does so, too.
bool throws_shadow(const Stand& stand, bool upper) { return stand.has_shadow() && stand.low != upper; }

uint32_t channel_of(int channel, float strength) {
    return static_cast<uint32_t>(std::lround(std::clamp(strength, 0.0f, 1.0f) * 255)) << (8 * channel);
}

// The higher something flies the lighter is its shadow.
float strength_of(const Stand& stand) { return 1 - static_cast<float>(std::clamp(stand.touch.air / 60, 0.0, 0.5)); }

// The row of its picture that is next to its shadow: the lowest one, or that at the surface which it stands in.
double lowest_of(const Stand& stand) { return stand.wading.deep > 0 ? stand.spot.foot - stand.wading.deep : stand.touch.y - stand.touch.air; }

// Moves what stands in the flat picture onto the floor: `across` is the way of one pixel to the right there, and `fall` that of one of height.
// The shadow of what flies lies where it would come down.
Matrix lay_down(const Stand& stand, float across_x, float across_y, float fall_x, float fall_y) {
    const float middle = static_cast<float>(stand.middle), foot = static_cast<float>(lowest_of(stand));
    const float x = middle + static_cast<float>(stand.spot.aside), y = static_cast<float>(stand.spot.y + stand.touch.y - stand.spot.foot);
    if (stand.type->flight > 0) across_x = 1, across_y = 0, fall_x = 0, fall_y = -1;  // it lies there as it does in the air
    return {{across_x, across_y, 0, 0, -fall_x, -fall_y, 0, 0, 0, 0, 1, 0, x - across_x * middle + foot * fall_x, y - across_y * middle + foot * fall_y, 0, 1}};
}
}  // namespace

void StormShade::open(Quality quality, const Size& size) {
    quality_ = quality;
    size_ = size;
    boughs_.open();
    still_.close();
    remove_canvases();
}

void StormShade::close() {
    boughs_.close();
    still_.close();
    remove_canvases();
}

void StormShade::remove_canvases() {
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
}

void StormShade::prepare(const Frame& frame) {
    if (!is_full(quality_)) return;
    for (int& canvas : canvases_) {
        if (canvas) continue;
        canvas = graphics_.add_surface(size_.width, size_.height);
        graphics_.set_fleeting(canvas, true);
    }
    // Whoever sees the whole forest at once does not see its shadows move.
    if (frame.camera.low() >= 1) {
        Frame still = frame;
        still.time = 0;  // One wind for all of its portions, whenever they are painted
        still_.paint(frame.atlas.land, size_.width, frame.lighting, [&](const Lighting::Sun& sun, double from, double to) {
            graphics_.set_blend_factors(2, 4, 2, 6);
            draw_scenery(still, true, {sun.fall.across, sun.fall.down, 0, 0}, {0, 0, 0, 1}, from, to, kForest);
        });
    }
    graphics_.set_target(canvases_[kHard]);
    graphics_.clear(0);
    graphics_.set_filter(true);
    draw_floors(frame);
    graphics_.reset_target();
    graphics_.set_blending(false);
    graphics_.set_target(canvases_[kAcross]);
    soften(frame, canvases_[kHard], true);
    graphics_.reset_target();
    graphics_.set_blending(true);
    graphics_.set_filter(false);
}

void StormShade::draw(const Frame& frame) {
    if (!is_full(quality_)) return draw_floors(frame);
    graphics_.set_blending(false);
    soften(frame, canvases_[kAcross], false);
    graphics_.set_blending(true);
}

void StormShade::draw_floors(const Frame& frame) {
    FloorPair::each(frame.atlas, [&](bool upper) {
        FloorPair::use(graphics_, frame.atlas, upper);
        graphics_.set_blend_factors(2, 4, 2, 6);  // shadows over each other are not darker than one
        boughs_.draw(frame);
        if (quality_ != Quality::kSmallest && frame.lighting.open() > 0) {
            const Rectangle& seen = frame.atlas.above;
            const Lighting::Sun& sun = frame.lighting.sun();
            const bool is_there = is_full(quality_) && frame.camera.low() >= 1 && still_.draw(sun);
            draw_walls(frame, upper);
            draw_scenery(frame, upper, {sun.fall.across, sun.fall.down, 0, 0}, {0, 0, 0, 1}, seen.top - 32 - Props::kDeepest, seen.bottom + 32, is_there ? kOthers : kEverything);
            draw_things(frame, upper);
        }
        for (int i = 0; i < (is_full(quality_) ? Lamps::kShadows : 0); i++) draw_lamp(frame, upper, i);
        draw_touches(frame, upper);
    });
    graphics_.set_shader(-1);
}

// Lightning is hard.
void StormShade::soften(const Frame& frame, int from, bool across) {
    const float much = 0.8f * (1 - 0.75f * frame.lighting.night().flash());
    graphics_.set_filter(true);
    graphics_.set_shader(shaders_[ShaderSet::kSoftDown]);
    const Rectangle& seen = frame.atlas.above;
    const float wide = static_cast<float>(size_.width), high = static_cast<float>(size_.height), columns = (seen.right - seen.left) / static_cast<float>(frame.atlas.light.width);
    put(graphics_, "Step", {across ? much / (wide * columns) : 0, across ? 0 : much / (high * frame.atlas.rows_of_light())});
    graphics_.set_view(0, 0, wide, high, {0, 0, size_.width, size_.height});
    put_picture(graphics_, from, {0, 0, wide, high});
    graphics_.set_shader(-1);
}

// Walls between the main light and the floor. The upper floor darkens the lower one, too.
void StormShade::draw_walls(const Frame& frame, bool upper) {
    graphics_.set_shader(shaders_[ShaderSet::kWallShade]);
    put(graphics_, "Fall", {frame.lighting.sun().fall.across, frame.lighting.sun().fall.down, upper ? 0 : kLowerFloor});
    const double top = frame.atlas.above.top - 32, bottom = frame.atlas.above.bottom;
    for (int pass = upper ? Relief::kUpperRim : Relief::kLowerRim; pass <= Relief::kUpper; pass++) {
        rooms_.each_part(static_cast<Relief::Pass>(pass), top, bottom, [&](const RoomModel& room, const Relief::Part& part) {
            const bool is_high = part.layer != Relief::kLevel || (!upper && pass >= Relief::kUpperRim);
            // The light from a window has its way free (windows.h).
            if (is_high && !frame.lighting.room(room.index).sunlight.has_sun()) graphics_.draw_mesh(room.relief_mesh, part.first, part.count, frame.flat);
        });
    }
}

// The shadows of what stands between two rows of a floor
void StormShade::draw_scenery(const Frame& frame, bool upper, const float (&from)[4], const float (&shade)[4], double top, double bottom, Scenery which) {
    // Scenery that reaches over the upper floor still throws its shadow on the lower one.
    const int first = upper ? Props::kOnUpper : Props::kOnLower, last = upper ? Props::kOnUpper : Props::kReachingUp;
    // What the light of a lamp does not reach throws no shadow either.
    const bool is_lamp = from[2] > 0;
    const double reach = is_lamp ? 1 / static_cast<double>(from[3]) : 0;
    if (is_lamp) top = std::max(top, from[1] - reach - Props::kDeepest), bottom = std::min(bottom, from[1] + reach + 32);
    const auto is_reached = [&](const Stand& stand) {
        constexpr double kBeside = 8, kDeep = 48;
        const double left = stand.left + stand.spot.aside - from[0], across = std::max({left - kBeside, -left - stand.form->width - kBeside, 0.0});
        const double foot = stand.spot.y - from[1], down = std::max({foot - std::max<double>(stand.form->height, kDeep) - kBeside, -foot - kBeside, 0.0});
        return !is_lamp || across * across + down * down < reach * reach;
    };
    const Look look(graphics_, shaders_, frame);
    for (const Props::Kind kind : {Props::kPlants, Props::kBodies}) {
        const bool is_around = rooms_.has_leaves() && shaders_.has(ShaderSet::kAroundPlantShade);
        graphics_.set_shader(shaders_[kind != Props::kPlants ? ShaderSet::kBodyShade : is_around ? ShaderSet::kAroundPlantShade : ShaderSet::kPlantShade]);
        look.put_scenery();
        look.put_plants();
        look.put_wind();
        put(graphics_, "From", from);
        put(graphics_, "Floor", upper ? 0 : kLowerFloor);
        put(graphics_, "Shade", shade);
        for (int group = first; group <= last && (which != kOthers || kind != Props::kPlants); group++) {
            const auto draw = [&](const RoomModel& room, const Props::Range& range) { graphics_.draw_mesh(room.props_mesh, range.first, range.count, look.picture(kind)); };
            rooms_.each_props(static_cast<Props::Group>(group), RoomModels::kEvery, top, bottom, draw, kind);
            if (kind == Props::kBodies) rooms_.each_props(static_cast<Props::Group>(group), RoomModels::kEvery, top, bottom, draw, Props::kShades);
        }
        if (which == kForest) return;
        for (const Stand& stand : frame.stands) {
            if (stand.cell.width == 0 || !throws_shadow(stand, upper) || frame.bodies.grows(stand) != (kind == Props::kPlants) || !is_reached(stand)) continue;
            frame.bodies.draw(stand, frame.camera, look.picture(kind), SolidThings::kShaded);
        }
    }
}

void StormShade::use_shapes(const Frame& frame) {
    graphics_.set_shader(shaders_[ShaderSet::kShape]);
    put(graphics_, "Canvas", {1.0f / static_cast<float>(frame.figures.width()), 1.0f / static_cast<float>(frame.figures.height())});
}

// Pictures of other things lie on the floor, slanted.
void StormShade::draw_things(const Frame& frame, bool upper) {
    constexpr float kRise = static_cast<float>(kSolidRise);  // the height of a pixel of a picture that stands
    const float x = frame.lighting.sun().fall.across * kRise, y = frame.lighting.sun().fall.down * kRise;
    use_shapes(frame);
    for (const Stand& stand : frame.stands) {
        if (!stand.form && throws_shadow(stand, upper)) draw_shape(frame, stand, lay_down(stand, 1, 0, x, y), channel_of(3, strength_of(stand)));
    }
}

// Its shape, in one of the channels but the first. That says how far above the feet a point is: there the shadow is softer.
void StormShade::draw_shape(const Frame& frame, const Stand& stand, const Matrix& move, uint32_t colour) {
    if (stand.figure.cell.width == 0) {
        graphics_.draw_shapes(stand.drawing, move, colour);
        return;
    }
    constexpr double kHighest = 64;
    Rectangle place = FigurePage::place_of(stand), part = frame.figures.part_of(stand);
    if (stand.wading.deep > 0) {
        const float seen = (static_cast<float>(lowest_of(stand)) - place.top) / (place.bottom - place.top);
        place.bottom = place.top + (place.bottom - place.top) * seen;
        part.bottom = part.top + (part.bottom - part.top) * seen;
    }
    Vertex* corner = graphics_.quads(1, frame.figures.colours());
    const auto add = [&](float x, float y, float u, float v) {
        const double high = std::clamp((stand.spot.foot - y) / kHighest, 0.0, 1.0);
        *corner++ = {x * move.at[0] + y * move.at[4] + move.at[12], x * move.at[1] + y * move.at[5] + move.at[13],
                     colour | static_cast<uint32_t>(std::lround(high * 255)), u, v};
    };
    add(place.left, place.top, part.left, part.top);
    add(place.right, place.top, part.right, part.top);
    add(place.right, place.bottom, part.right, part.bottom);
    add(place.left, place.bottom, part.left, part.bottom);
}

// The same away from a lamp. The picture is turned towards it first, so that its shadow is never only a line.
void StormShade::draw_lamp(const Frame& frame, bool upper, int number) {
    const Lamp& lamp = frame.lighting.lamps().at(number);
    const float strength = frame.lighting.lamps().shadow(number);
    if (strength <= 0) return;
    const int channel = 1 + number % 2;
    if (!lamp.on_scenery) {
        const float height = std::max(lamp.z - (upper ? 0 : kLowerFloor), 8.0f), most = 0.85f * strength;
        const Rectangle& seen = frame.atlas.above;
        draw_scenery(frame, upper, {lamp.x, lamp.y, height, 1 / lamp.reach}, {0, channel == 1 ? most : 0, channel == 2 ? most : 0, 0}, seen.top - 32 - Props::kDeepest, seen.bottom + 32);
    }
    use_shapes(frame);
    for (const Stand& stand : frame.stands) {
        if (stand.form || !throws_shadow(stand, upper) || stand.is_his(lamp.worn)) continue;
        const float z = static_cast<float>(stand.spot.z);
        const Lamp::Arrival light = lamp.arrive(static_cast<float>(stand.middle + stand.spot.aside), static_cast<float>(stand.spot.y), z);
        const float far = std::hypot(light.across, light.down);
        if (light.part < 0.05f || far < 9) continue;
        const float x = -light.across / far, y = -light.down / far, length = std::clamp(far / std::max(lamp.z - z, 8.0f) * 0.55f, 0.3f, 1.5f);
        const float turn = y > 0 ? -1.0f : 1.0f;  // never the wrong way around
        const float most = std::min(light.part * 1.65f, 0.84f) * std::clamp((far - 9) / 5, 0.0f, 1.0f) * strength * strength_of(stand);
        draw_shape(frame, stand, lay_down(stand, -y * turn, x * turn, x * length, y * length), channel_of(channel, most));
    }
}

// Where something meets the floor it is dark. What is in the air leaves a larger and lighter mark.
void StormShade::draw_touches(const Frame& frame, bool upper) {
    graphics_.set_shader(shaders_[ShaderSet::kTouch]);
    const double top = frame.atlas.above.top - 16, bottom = frame.atlas.above.bottom + 16;
    rooms_.each_props(upper ? Props::kFeetUpper : Props::kFeetLower, RoomModels::kEvery, top, bottom, [&](const RoomModel& room, const Props::Range& range) {
        graphics_.draw_mesh(room.props_mesh, range.first, range.count, frame.flat);
    });
    const auto add = [&](double x, double y, double wide, double deep, float strength, bool round) {
        const uint32_t colour = channel_of(0, strength) | (round ? 0xffff0000 : 0xff000000);
        const float left = static_cast<float>(x - wide), right = static_cast<float>(x + wide);
        const float upper_end = static_cast<float>(y - deep), lower_end = static_cast<float>(y + deep);
        Vertex* const corner = graphics_.quads(1, frame.flat);
        corner[0] = {left, upper_end, colour, -1, -1};
        corner[1] = {right, upper_end, colour, 1, -1};
        corner[2] = {right, lower_end, colour, 1, 1};
        corner[3] = {left, lower_end, colour, -1, 1};
    };
    constexpr float kStrength = 0.90f;
    for (const Stand& stand : frame.stands) {
        if (!throws_shadow(stand, upper) || (stand.form && stand.cell.width == 0) || stand.touch.half <= 0 || stand.twin) continue;
        const double air = stand.touch.air, half = stand.touch.half;
        if (stand.form && air < 2) {
            for (const SolidFaces::Foot& foot : frame.bodies.feet(stand)) {
                add(stand.left + stand.spot.aside + foot.x, stand.spot.y + foot.y, foot.wide, foot.deep, kStrength, foot.round);
            }
            continue;
        }
        // Below the middle of its feet and of its side. Close to them it is darkest.
        const double x = stand.touch.x + stand.spot.aside, y = stand.spot.y + stand.touch.y - stand.spot.foot + 0.8, deep = std::min(half * 0.46, 8.0);
        const float near = static_cast<float>(1 - std::clamp(air / 26, 0.0, 0.75)) * stand.figure.seen;
        add(x, y, half + 3.2 + air * 0.08, deep + 2.6 + air * 0.04, kStrength * near, true);
        if (air < 2) add(x, y, half + 0.6, std::min(deep, 3.0) + 0.8, stand.figure.seen, true);
    }
}
}  // namespace beyond
