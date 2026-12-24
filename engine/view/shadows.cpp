#include "view/shadows.h"

#include <algorithm>
#include <cmath>

#include "view/figure_page.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kRagged = 1.35f;  // the edges of a hole in a roof reach so far beyond its size

// What flies above a floor does so, too.
bool throws_shadow(const Stand& stand, bool upper) {
    return stand.casts && stand.low != upper && !stand.raised && stand.inside < Stand::kDeepInside;
}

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

void Shadows::open(Quality quality, const Size& size) {
    quality_ = quality;
    size_ = size;
    below_ = size.height > Atlas::kHeight ? 0 : kKept + kThrown;
    for (int i = 0; i < (is_full(quality) ? kCanvases : 1); i++) canvases_[i] = graphics_.add_surface(size.width, size.height + (i == kSoft ? below_ : 0));
    boughs_.open();
    lamps_.open(quality);
    thrown_.open(quality);
}

void Shadows::close() {
    maps_.close();
    boughs_.close();
    lamps_.close();
    thrown_.close();
    still_.close();
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
}

void Shadows::draw(const Frame& frame) {
    // Whoever sees the whole forest at once does not see its shadows move.
    const bool is_still = is_full(quality_) && frame.camera.low() >= 1;
    if (is_still) {
        Frame still = frame;
        still.time = 0;  // One wind for all of its portions, whenever they are painted
        still_.paint(frame.atlas.land, size_.width, frame.lighting, [&](const Lighting::Sun& sun, double from, double to) {
            graphics_.set_blend_factors(2, 4, 2, 6);
            draw_scenery(still, true, {sun.across, sun.down, 0, 0}, {0, 0, 0, 1}, from, to, kForest);
        });
    }
    graphics_.set_target(canvases_[kHard]);
    graphics_.clear(0);
    graphics_.set_filter(true);
    FloorPair::each(frame.atlas, [&](bool upper) {
        FloorPair::use(graphics_, frame.atlas, upper);
        if (!is_full(quality_)) draw_sunlight(frame, upper);
        graphics_.set_blend_factors(2, 4, 2, 6);  // shadows over each other are not darker than one
        boughs_.draw(frame);
        if (quality_ != Quality::kSmallest && frame.lighting.open() > 0) {
            const Rectangle& seen = frame.atlas.above;
            const Lighting::Sun& sun = frame.lighting.sun();
            draw_walls(frame, upper);
            draw_scenery(frame, upper, {sun.across, sun.down, 0, 0}, {0, 0, 0, 1}, seen.top - 32 - Props::kDeepest, seen.bottom + 32, is_still && still_.draw(sun) ? kOthers : kEverything);
            draw_things(frame, upper);
        }
        for (int i = 0; i < (is_full(quality_) ? Lamps::kShadows : 0); i++) draw_lamp(frame, upper, i);
        draw_touches(frame, upper);
    });
    graphics_.set_shader(-1);
    graphics_.reset_target();
    has_walls_ = false;
    rooms_.each([&](const RoomModel& room) { has_walls_ = has_walls_ || room.relief.walls; });
    if (has_walls_) {
        maps_.update();
        lamps_.draw(frame, maps_);
        thrown_.draw(frame, maps_, lamps_, canvases_[kHard]);
    }
    if (is_full(quality_)) soften(frame, 1 - 0.75f * frame.lighting.night().flash());  // lightning is hard
    graphics_.set_filter(false);
}

FloorPair::Mapping Shadows::mapping(const Atlas& atlas, bool upper) const {
    FloorPair::Mapping on = FloorPair::mapping(atlas, upper);
    const float part = static_cast<float>(size_.height) / static_cast<float>(size_.height + below_);
    if (is_full(quality_)) on.numbers[1] *= part, on.numbers[3] *= part;
    return on;
}

// What falls in through windows, with their pattern. The better qualities find out for every pixel by themselves.
void Shadows::draw_sunlight(const Frame& frame, bool upper) {
    const float floor = upper ? 0 : kLowerFloor;
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Sunlight& light = frame.lighting.room(room.index).sunlight;
        if (!light.has_sun()) return;
        if (!begun) {
            graphics_.set_shader(shaders_[ShaderSet::kSunPatch]);
            graphics_.set_blend_factors(2, 2, 2, 2);
        }
        begun = true;
        Look(graphics_, shaders_, frame).put_sunlight(frame.lighting.room(room.index));
        for (int i = 0; i < light.count; i++) {
            const RoomWindow& window = light.panes[i].window;
            const RoomWindow::Shape& shape = shape_of(window.style);
            const float soft = std::max(0.25f + 0.013f * (static_cast<float>(window.middle.z) - floor), 0.6f), half = shape.half * kRagged + soft, tall = shape.tall * kRagged + soft;
            const uint32_t colour = channel_of(3, soft / 64);
            Vertex* corner = graphics_.quads(1, graphics_.plain().texture);
            const auto add = [&](float x, float y) {
                const RoomWindow::Way at = window.at(x, y, 0);
                const float fallen = static_cast<float>(at.z) - floor;
                *corner++ = {static_cast<float>(at.x) + light.across * fallen, static_cast<float>(at.y) + light.down * fallen, colour, x, y};
            };
            add(-half, -tall);
            add(half, -tall);
            add(half, tall);
            add(-half, tall);
        }
    });
    if (begun) graphics_.set_shader(-1);
}

// Walls between the main light and the floor. The upper floor darkens the lower one, too.
void Shadows::draw_walls(const Frame& frame, bool upper) {
    graphics_.set_shader(shaders_[ShaderSet::kWallShade]);
    put(graphics_, "Fall", {frame.lighting.sun().across, frame.lighting.sun().down, upper ? 0 : kLowerFloor});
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
void Shadows::draw_scenery(const Frame& frame, bool upper, const float (&from)[4], const float (&shade)[4], double top, double bottom, Scenery which) {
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
        graphics_.set_shader(shaders_[kind == Props::kPlants ? ShaderSet::kPlantShade : ShaderSet::kBodyShade]);
        look.put_scenery();
        look.put_plants();
        look.put_wind();
        put(graphics_, "From", from);
        put(graphics_, "Floor", upper ? 0 : kLowerFloor);
        put(graphics_, "Shade", shade);
        for (int group = first; group <= last && (which != kOthers || kind != Props::kPlants); group++) {
            rooms_.each_props(static_cast<Props::Group>(group), RoomModels::kEvery, top, bottom, [&](const RoomModel& room, const Props::Range& range) {
                graphics_.draw_mesh(room.props_mesh, range.first, range.count, look.picture(kind));
            }, kind);
        }
        if (which == kForest) return;
        for (const Stand& stand : frame.stands) {
            if (stand.cell.width == 0 || !throws_shadow(stand, upper) || frame.bodies.grows(stand) != (kind == Props::kPlants) || !is_reached(stand)) continue;
            frame.bodies.draw(stand, frame.camera, look.picture(kind), SolidThings::kShaded);
        }
    }
}

void Shadows::use_shapes() {
    graphics_.set_shader(shaders_[ShaderSet::kShape]);
    put(graphics_, "Canvas", {1.0f / FigurePage::kWidth, 1.0f / FigurePage::kHeight});
}

// Pictures of other things lie on the floor, slanted.
void Shadows::draw_things(const Frame& frame, bool upper) {
    constexpr float kRise = static_cast<float>(kSolidRise);  // the height of a pixel of a picture that stands
    const float x = frame.lighting.sun().across * kRise, y = frame.lighting.sun().down * kRise;
    use_shapes();
    for (const Stand& stand : frame.stands) {
        if (!stand.form && throws_shadow(stand, upper)) draw_shape(frame, stand, lay_down(stand, 1, 0, x, y), channel_of(3, strength_of(stand)));
    }
}

// Its shape, in one of the channels but the first. That says how far above the feet a point is: there the shadow is softer.
void Shadows::draw_shape(const Frame& frame, const Stand& stand, const Matrix& move, uint32_t colour) {
    if (stand.figure.cell.width == 0) {
        graphics_.draw_shapes(stand.drawing, move, colour);
        return;
    }
    constexpr double kHighest = 64;
    Rectangle place = FigurePage::place_of(stand), part = FigurePage::part_of(stand);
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
void Shadows::draw_lamp(const Frame& frame, bool upper, int number) {
    const Lamp& lamp = frame.lighting.lamps().at(number);
    const float strength = frame.lighting.lamps().shadow(number);
    if (strength <= 0) return;
    const int channel = 1 + number % 2;
    if (!lamp.on_scenery) {
        const float height = std::max(lamp.z - (upper ? 0 : kLowerFloor), 8.0f), most = 0.85f * strength;
        const Rectangle& seen = frame.atlas.above;
        draw_scenery(frame, upper, {lamp.x, lamp.y, height, 1 / lamp.reach}, {0, channel == 1 ? most : 0, channel == 2 ? most : 0, 0}, seen.top - 32 - Props::kDeepest, seen.bottom + 32);
    }
    use_shapes();
    for (const Stand& stand : frame.stands) {
        if (stand.form || !throws_shadow(stand, upper)) continue;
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
void Shadows::draw_touches(const Frame& frame, bool upper) {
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

void Shadows::soften(const Frame& frame, float much) {
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    const float wide = static_cast<float>(size_.width), high = static_cast<float>(size_.height);
    for (int i = kAcross; i <= kSoft; i++) {
        const bool across = i == kAcross;
        graphics_.set_target(canvases_[i]);
        graphics_.set_shader(shaders_[ShaderSet::kSoftDown]);
        const float rows = frame.atlas.rows_of_light(), columns = (frame.atlas.above.right - frame.atlas.above.left) / static_cast<float>(frame.atlas.light.width);
        put(graphics_, "Step", {across ? 0.8f * much / (wide * columns) : 0, across ? 0 : 0.8f * much / (high * rows)});
        put_picture(graphics_, canvases_[i - 1], {0, 0, wide, high});
        graphics_.set_shader(-1);
        if (!across && below_) add_walls(frame);
        graphics_.reset_target();
    }
    graphics_.set_blending(true);
}

// Below the shadows: four pictures of what walls keep from the lamps, side by side, and two of what the floors throw back.
void Shadows::add_walls(const Frame& frame) {
    constexpr float kWidth = Atlas::kWidth, kTop = Atlas::kHeight, kMiddle = kTop + kKept;
    if (!has_walls_) {
        Vertex* const corner = graphics_.quads(1, graphics_.plain().texture);
        const float u = graphics_.plain().u, v = graphics_.plain().v;
        constexpr uint32_t kNothing = 0xff000000;
        corner[0] = {0, kMiddle, kNothing, u, v};
        corner[1] = {kWidth / 2, kMiddle, kNothing, u, v};
        corner[2] = {kWidth / 2, kAll, kNothing, u, v};
        corner[3] = {0, kAll, kNothing, u, v};
        return;
    }
    for (int i = 0; i < 4; i++) {
        const float left = static_cast<float>(i) * kWidth / 2;
        lamps_.show(i % 2 != 0, i > 1, frame.atlas.above, {left, kTop, left + kWidth / 2, kMiddle});
    }
    for (const bool upper : {false, true}) {
        const float left = upper ? kWidth / 4 : 0;
        thrown_.show(upper, frame.atlas.above, {left, kMiddle, left + kWidth / 4, kAll});
    }
}

}  // namespace beyond
