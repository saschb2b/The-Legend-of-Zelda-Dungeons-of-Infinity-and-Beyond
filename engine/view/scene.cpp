#include "view/scene.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"
#include "view/sparks.h"

namespace beyond {

namespace {
constexpr double kDegree = 3.14159265358979323846 / 180;
constexpr int kFirstLevel[] = {kLevelLower, kLevelUpper, kLevelAboveUpper, kLevelHighest};
constexpr int kLastLevel[] = {kLevelAboveLower, kLevelUpper, kLevelAboveUpper, kLevelHighest};
constexpr int kFirstGroup[] = {Props::kOnLower, Props::kReachingUp, 0, 0}, kLastGroup[] = {Props::kOnLower, Props::kOnUpper, -1, -1};
}  // namespace

void Scene::open(int scale, Quality quality) {
    scale_ = scale;
    quality_ = quality;
    flat_ = graphics_.add_surface(atlas.width(), atlas.height());
    canvas_ = graphics_.add_surface(width(), height());
    shadows_.open(quality);
    if (is_lit()) light_map_.open(quality);
    if (quality == Quality::kFull) mirror_.open(scale);
}

void Scene::close() {
    if (flat_) graphics_.remove_texture(flat_);
    if (canvas_) graphics_.remove_texture(canvas_);
    flat_ = canvas_ = 0;
    shadows_.close();
    light_map_.close();
    mirror_.close();
}

void Scene::begin(double x, double y) {
    camera.x = x;
    camera.y = y;
    atlas.look_at(x, y);
    graphics_.set_target(flat_);
    graphics_.clear(0);
    graphics_.reset_target();
}

void Scene::begin_flat(Atlas::Place place, Ground ground) {
    graphics_.set_target(flat_);
    atlas.use(graphics_, place);
    graphics_.set_blend_factors(5, 6, 2, 6);  // so that alpha says how much of the floor is there
    if (ground != kFloor) mark(ground);
}

void Scene::mark(Ground ground) {
    constexpr float kMarks[] = {1, 0.98f, 0.94f, 0.90f};  // kGround in light_shaders.h knows them
    if (is_lit()) graphics_.set_alpha_mark(kMarks[ground]);
}

void Scene::look(const Matrix& view) {
    graphics_.set_matrix(Graphics::kView, view);
    graphics_.set_matrix(Graphics::kProjection, camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
}

int Scene::draw(const std::vector<Stand>& stands, const Lighting& lighting, const Moment& moment, int64_t time) {
    const Graphics::Settings before = graphics_.settings();
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_blending(true);
    draw_painted(stands);
    const Frame frame{stands, lighting, moment, {lighting.mood().wind, static_cast<float>(time % 100000)}, time};
    shadows_.draw(atlas, flat_, stands, lighting, frame.scenery);
    if (is_lit()) light_map_.draw(atlas, {flat_, lighting, shadows_, frame.scenery, time});
    if (mirror_.canvas()) mirror_.draw({camera, atlas, flat_, stands, frame.scenery});

    graphics_.set_target(canvas_);
    if (is_lit()) draw_back(frame);
    else graphics_.clear(0xff000000);
    for (int pass = kAtLower; pass < kPasses; pass++) {
        drape(frame, static_cast<Pass>(pass));
        draw_things(frame, static_cast<Pass>(pass));
    }
    if (is_lit()) draw_sparks(graphics_, camera, lighting, moment, time);
    else draw_dust(time);
    graphics_.reset_target();
    graphics_.set_settings(before);
    return canvas_;
}

// Wall lights, switches and the like belong to the flat picture of their floor.
void Scene::draw_painted(const std::vector<Stand>& stands) {
    for (const Atlas::Place place : {Atlas::kFloorBelow, Atlas::kFloorAbove}) {
        begin_flat(place, kDry);
        const bool upper = place == Atlas::kFloorAbove;
        for (const Stand& stand : stands) {
            const bool painted = stand.is_painted() && (stand.level == kLevelUpper) == upper, falls = upper && stand.type->kind == ThingType::kFall;
            if (!painted && !falls) continue;
            mark(falls ? kFloor : stand.type->shines ? kFire : kDry);
            graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
        }
        end_flat();
    }
}

void Scene::draw_back(const Frame& frame) {
    graphics_.set_view(0, 0, kWidth, kHeight, {0, 0, width(), height()});
    graphics_.set_blending(false);
    graphics_.set_shader(shaders_[ShaderSet::kBack]);
    put(graphics_, "Back", frame.lighting.mood().back);
    put_picture(graphics_, graphics_.plain().texture, {0, 0, kWidth, kHeight}, 16);
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
}

// How the present shader reads the flat pictures.
void Scene::use_flat() {
    put(graphics_, "Canvas", {1 / static_cast<float>(atlas.width()), 1 / static_cast<float>(atlas.height()), static_cast<float>(scale_) / static_cast<float>(atlas.density)});
}

// --- Relief ----------------------------------------------------------------------------------------------------------

// Lays the flat pictures of a pass over the heights of the rooms.
void Scene::drape(const Frame& frame, Pass pass) {
    constexpr Relief::Pass kReliefs[] = {Relief::kLower, Relief::kUpper, Relief::kHigher, Relief::kRoof};
    const Atlas::Place place = static_cast<Atlas::Place>(pass);
    const Atlas::Mapping light = is_lit() ? light_map_.cell(place) : Atlas::Mapping{};
    const float(&cell)[4] = light.numbers;
    look(camera.ground());
    graphics_.set_filter(true);
    // With real light alpha keeps the rows of the picture.
    is_lit() ? graphics_.set_blend_factors(2, 6, 1, 2) : graphics_.set_blend_factors(2, 6, 2, 6);
    graphics_.set_shader(shaders_[ShaderSet::kRelief]);
    use_flat();
    if (is_lit()) {
        const float edge_x = 0.5f / static_cast<float>(graphics_.width(light_map_.canvas())), edge_y = 0.5f / static_cast<float>(graphics_.height(light_map_.canvas()));
        put(graphics_, "Cell", {cell[0] + edge_x, cell[1] + edge_y, cell[0] + cell[2] - edge_x, cell[1] + cell[3] - edge_y});
        put_texture(graphics_, "Light", light_map_.canvas(), Graphics::kFiltered);
        put_texture(graphics_, "Noise", shaders_.noise(), Graphics::kFiltered | Graphics::kRepeated);
        put_texture(graphics_, "Mirror", mirror_.canvas(), Graphics::kFiltered);
        put(graphics_, "Screen", {1 / static_cast<float>(width()), 1 / static_cast<float>(height()), pass == kAtLower ? 0.0f : 1.0f});
    } else {
        put(graphics_, "Dark", pass <= kAtUpper ? 0.42f : 0);
        put_texture(graphics_, "Shadow", shadows_.canvas(), Graphics::kFiltered);
    }
    const Area flat = atlas.area(place);
    const float density = static_cast<float>(atlas.density);
    // The picture that is read beside the flat one: that of the light, or the shadows.
    const Atlas::Mapping beside = is_lit() ? Atlas::Mapping{{cell[0] - atlas.x * cell[2] / Atlas::kWidth, cell[1] - atlas.y * cell[3] / Atlas::kHeight,
                                                             cell[2] / Atlas::kWidth, cell[3] / Atlas::kHeight}}
                                           : shadows_.mapping(atlas, pass == kAtUpper);
    // The rims come first: during a room change each lies under the other room.
    const Relief::Pass order[2] = {pass == kAtLower ? Relief::kLowerRim : Relief::kUpperRim, kReliefs[pass]};
    for (int turn = pass > kAtUpper ? 1 : 0; turn < 2; turn++) {
        if (turn == 1 && pass == kAtUpper) end_ceilings(frame);
        each_part(order[turn], [&](const RoomModel& room, const Relief::Part& part) {
            const Atlas::Edges edges = atlas.edges(room.left, room.top, room.right, room.bottom, place);
            const float(&at)[4] = edges.part;
            const float left = static_cast<float>(flat.x) + (at[0] - atlas.x) * density, top = static_cast<float>(flat.y) + (at[1] - atlas.y) * density;
            const float rim = 0.125f * density;
            put(graphics_, "Edges", at);
            put(graphics_, "Flat", {left, top, density, density});
            put(graphics_, "Inside", {left + rim, top + rim, left + at[2] * density - rim, top + at[3] * density - rim});
            put(graphics_, "Rim", {order[turn] == Relief::kLower || order[turn] == Relief::kUpper ? 0.0f : 1.0f, room.relief.sky ? 1.0f : 0.0f});
            const Lighting::Room& lit = frame.lighting.room(room.index);
            put(graphics_, "Pools", lit.open);
            put(graphics_, "Water", {lit.mood.water, lit.rain ? 1.0f : 0, lit.mood.polish, static_cast<float>(frame.time % 100000)});
            put(graphics_, "Beside", {beside.numbers[0] + at[0] * beside.numbers[2], beside.numbers[1] + at[1] * beside.numbers[3], beside.numbers[2], beside.numbers[3]});
            graphics_.draw_mesh(room.relief_mesh, part.first, part.count, flat_);
        });
    }
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

// Where the ceiling of a room ends there is only the glow around it to be seen, not the lower floor and not the rims of other rooms.
void Scene::end_ceilings(const Frame& frame) {
    graphics_.set_shader(shaders_[ShaderSet::kBeyond]);
    put(graphics_, "Back", is_lit() ? frame.lighting.mood().back : Colour{});
    put(graphics_, "Screen", {1 / static_cast<float>(width()), 1 / static_cast<float>(height())});
    each_part(Relief::kBeyond, [&](const RoomModel& room, const Relief::Part& part) { graphics_.draw_mesh(room.relief_mesh, part.first, part.count, flat_); });
    graphics_.set_shader(shaders_[ShaderSet::kRelief]);
}

// --- Scenery and things ----------------------------------------------------------------------------------------------

// Where a point of the room is in the picture, from 0 at the top to 1.
float Scene::row_of(double x, double y, double z) const { return static_cast<float>(camera.project(x, y, z).y / kHeight); }

// The scenery of a group whose feet lie between two rows, in pieces that are blurred alike.
void Scene::draw_scenery(const Frame& frame, int group, double from, double to) {
    constexpr double kPiece = 32;
    const double first = std::max(from, camera.y - 64), last = std::min(to, camera.y + kHeight + 96);
    for (double top = first; top < last;) {
        const double bottom = is_lit() ? std::min((std::floor(top / kPiece) + 1) * kPiece, last) : last;
        if (rooms_.has_props(static_cast<Props::Group>(group), top, bottom)) {
            look(camera.ground());
            graphics_.set_filter(true);
            graphics_.set_blend_factors(2, 6, 1, 2);
            // At the far end what stands is as sharp as its foot. Close by every row of it is as sharp as the floor beside it.
            const float row = row_of(camera.x + kWidth / 2, (top + bottom) / 2, 0);
            if (row < 0.5f) graphics_.set_alpha_mark(row);
            graphics_.set_shader(shaders_[ShaderSet::kScenery]);
            frame.scenery.use(graphics_, atlas);
            use_flat();
            const Area flat = atlas.area(Atlas::kScenery);
            put(graphics_, "Flat", {static_cast<float>(flat.x), static_cast<float>(flat.y), static_cast<float>(flat.width), static_cast<float>(flat.height)});
            put(graphics_, "Lean", {0, static_cast<float>(-TiltedCamera::kCosine * camera.upright()), static_cast<float>(TiltedCamera::kSine * camera.upright())});
            if (is_lit()) {
                put_texture(graphics_, "Light", light_map_.canvas(), Graphics::kFiltered);
                put(graphics_, "LightMap", light_map_.cell(Atlas::kScenery).numbers);
            }
            rooms_.draw_props(static_cast<Props::Group>(group), top, bottom, flat_);
            if (row < 0.5f) mark_walls(group, top, bottom);
            graphics_.set_shader(-1);
            graphics_.set_filter(false);
        }
        top = bottom;
    }
}

// The walls of a house are as sharp as its front, though they are drawn with what stands at its back.
void Scene::mark_walls(int group, double from, double to) {
    graphics_.set_colour_writes(false, false, false, true);
    rooms_.each_wall(static_cast<Props::Group>(group), from, to, [&](const RoomModel& room, const Props::Wall& wall) {
        graphics_.set_alpha_mark(row_of(camera.x + kWidth / 2, wall.foot, 0));
        graphics_.draw_mesh(room.props_mesh, wall.first, wall.count, flat_);
    });
    graphics_.set_colour_writes(true, true, true, true);
}

// Things and scenery from the back to the front.
void Scene::draw_things(const Frame& frame, Pass pass) {
    if (pass == kAtTop && is_lit() && frame.moment.strength() > 0) draw_shaft(frame.moment);
    for (int level = kFirstLevel[pass]; level <= kLastLevel[pass]; level++) {
        const int last_group = level == kFirstLevel[pass] ? kLastGroup[pass] : -1;
        const auto scenery = [&](double from, double to) {
            for (int group = kFirstGroup[pass]; group <= last_group; group++) draw_scenery(frame, group, from, to);
        };
        each_from_the_back(frame.stands, level, scenery, [&](const Stand& stand) {
            if (stand.is_cut()) graphics_.set_clip(open_part(stand));
            draw_thing(frame, stand);
            if (stand.is_cut()) graphics_.set_clip({});
        });
    }
}

// Where the scene shows the part of a standing thing that is not cut off.
Area Scene::open_part(const Stand& stand) const {
    const auto at = [&](float x, float y) {
        TiltedCamera::Point point = camera.project(x, stand.spot.y, stand.spot.z);
        point.y += (y - stand.spot.foot) * point.size;
        return point;
    };
    const TiltedCamera::Point first = at(stand.open.left, stand.open.top), last = at(stand.open.right, stand.open.bottom);
    const auto pixel = [&](double place, int size) { return static_cast<int>(std::lround(std::clamp(place * scale_, 0.0, static_cast<double>(size)))); };
    const int left = pixel(first.x, width()), top = pixel(first.y, height());
    return {left, top, std::max(pixel(last.x, width()) - left, 1), std::max(pixel(last.y, height()) - top, 0)};
}

void Scene::draw_thing(const Frame& frame, const Stand& stand) {
    constexpr float kOwnLight = 0.9f;      // of what shines. More would hide its drawing
    constexpr float kOutstanding = 0.25f;  // of the room above white, so that a drawing is a little brighter than the floor in the same light
    if (&stand == frame.moment.find() && is_lit()) draw_rays(frame, stand);
    switch (stand.type->kind) {
        case ThingType::kSky:
        case ThingType::kFloor: look(camera.ground(stand.low ? kLowerFloor : 0)); break;
        case ThingType::kCover: look(camera.flat()); break;
        case ThingType::kPainted: look(stand.raised ? camera.standing(stand.spot) : camera.ground(stand.spot.z)); break;
        default: look(camera.standing(stand.spot)); break;
    }
    if (!is_lit()) {
        graphics_.draw_recording(stand.drawing, {});
        return;
    }
    Lighting::Figure figure = frame.lighting.figure(stand.middle, stand.spot.y, stand.spot.z);
    const bool found = &stand == frame.moment.find(), shines = stand.type->shines;
    if (stand.type->kind == ThingType::kFall) figure.edge = {};  // its water goes on at the top
    if (stand.type->falls) figure = {frame.lighting.away_from_lamps(stand.middle, stand.spot.y), {}, 0, 0};
    if (found) figure = {{1, 1, 1}, {}, 0, 0};
    if (shines) figure = {{kOwnLight, kOwnLight, kOwnLight}, {}, 0, 0};
    const TiltedCamera::Point foot = camera.project(stand.middle, stand.spot.y, stand.spot.z);
    const float row = static_cast<float>(foot.y / kHeight);
    // Nobody gets lost in the haze at the far end.
    const float far = std::clamp(1 - row / 0.45f, 0.0f, 1.0f);
    figure.light = figure.light * (1 + frame.lighting.mood().haze_strength * far * far * (3 - 2 * far));
    const float scale = static_cast<float>(scale_), size = static_cast<float>(foot.size) * scale;
    const bool body = stand.type->casts && !stand.raised && stand.below < Stand::kMostBelow;
    const bool round = !shines && !stand.type->falls && stand.type->kind != ThingType::kFall;
    const float form[4] = {round ? 0.24f : 0, body ? static_cast<float>(foot.y + stand.below) * scale : 0, 1 / (20 * size), scale};
    for (const ShaderSet::Kind kind : {ShaderSet::kFigure, ShaderSet::kGameFigure}) {
        graphics_.set_shader(shaders_[kind]);
        put(graphics_, "FigureLight", {figure.light.red, figure.light.green, figure.light.blue, shines ? 1 : kOutstanding});
        put(graphics_, "FigureEdge", figure.edge);
        put(graphics_, "FigureWay", {figure.across * scale, figure.down * scale});
        put(graphics_, "FigureForm", form);
    }
    graphics_.set_shader(-1);
    // Whoever moves far away or close by is a little sharper than the floor there.
    const float sharp = std::clamp(row, 0.27f, 0.80f);
    graphics_.set_alpha_mark(stand.type->kind == ThingType::kSky ? 0.5f : (row + sharp) * 0.5f);
    graphics_.draw_recording(stand.drawing, {shaders_[ShaderSet::kFigure], shaders_[ShaderSet::kGameFigure], Graphics::Retouch::kNewAlpha, false});
}

// The light on Link who has found something. What he holds up is drawn over it and keeps its colours.
void Scene::draw_shaft(const Moment& moment) {
    constexpr double kWide = 17, kBelow = 8;
    const TiltedCamera::Point foot = camera.project(moment.x(), moment.y(), moment.z());
    const float bottom = static_cast<float>(foot.y + kBelow), wide = static_cast<float>(foot.size * kWide), middle = static_cast<float>(foot.x);
    if (bottom <= 0) return;
    graphics_.set_view(0, 0, kWidth, kHeight, {0, 0, width(), height()});
    graphics_.set_blend_factors(2, 4, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kShaft]);
    put(graphics_, "Shaft", {bottom / kHeight, static_cast<float>(kBelow / kHeight), moment.strength()});
    put_picture(graphics_, graphics_.plain().texture, {middle - wide, 0, middle + wide, bottom});
    graphics_.set_shader(-1);
}

// Behind something found.
void Scene::draw_rays(const Frame& frame, const Stand& stand) {
    constexpr float kWide = 74;
    const float x = static_cast<float>(stand.middle), y = static_cast<float>(stand.spot.foot + stand.below) - 8, part = frame.moment.part();
    look(camera.standing(stand.spot));
    graphics_.set_shader(shaders_[ShaderSet::kRays]);
    graphics_.set_blend_factors(2, 2, 1, 2);
    put(graphics_, "Turning", {static_cast<float>(frame.time % 100000), part * part});
    put_picture(graphics_, graphics_.plain().texture, {x - kWide, y - kWide, x + kWide, y + kWide});
    graphics_.set_shader(-1);
}

// Dust drifts through indoor light, close to the camera.
void Scene::draw_dust(int64_t time) {
    const RoomModel* const here = rooms_.current();
    if (!here || !here->relief.indoors) return;
    graphics_.set_view(0, 0, kWidth, kHeight, {0, 0, width(), height()});
    graphics_.set_blend_mode(1);
    constexpr int kSpecks = 16;
    const Graphics::Plain plain = graphics_.plain();
    Vertex* corner = graphics_.quads(kSpecks, plain.texture);
    const double frame = static_cast<double>(time);
    const auto around = [](double at, double length) { return at - std::floor(at / length) * length; };
    for (int i = 0; i < kSpecks; i++) {
        const double pace = 0.05 + (i % 5) * 0.022, size = 0.3 + (i % 3) * 0.2;
        const double x = around(i * 61.7 + frame * pace - camera.x * 0.25, 272) + std::sin((frame * 0.7 + i * 47) * kDegree) * 5 - 8;
        const double y = around(i * 37.3 - frame * pace * 0.6 - camera.y * 0.25, 240) - 8;
        const double bright = 0.2 + 0.14 * std::sin((frame * 1.3 + i * 80) * kDegree);
        const uint32_t colour = 0xB0E8FF | static_cast<uint32_t>(std::lround(bright * 255)) << 24;
        const float left = static_cast<float>(x - size), right = static_cast<float>(x + size + 1);
        const float top = static_cast<float>(y - size), bottom = static_cast<float>(y + size + 1);
        *corner++ = {left, top, colour, plain.u, plain.v};
        *corner++ = {right, top, colour, plain.u, plain.v};
        *corner++ = {right, bottom, colour, plain.u, plain.v};
        *corner++ = {left, bottom, colour, plain.u, plain.v};
    }
    graphics_.set_blend_mode(0);
}

}  // namespace beyond
