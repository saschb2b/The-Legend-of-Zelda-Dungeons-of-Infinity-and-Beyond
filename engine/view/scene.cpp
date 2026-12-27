#include "view/scene.h"

#include <algorithm>
#include <cmath>

#include "view/kept_floor.h"
#include "view/shader_tools.h"
#include "view/valley.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {
constexpr double kAbove = 40, kBelow = 40;  // so far beyond the picture a room can still be seen in it
constexpr float kSunnyRock = 1.55f;         // The game draws cliffs under the open sky as if the sun lay on them.
constexpr float kHalfThere = 0.175f;        // with so much light a corner of a relief is half there (relief_shaders.h)
}

Scene::Scene(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms)
    : roofs(graphics, rooms), water(graphics, shaders, rooms), graphics_(graphics), shaders_(shaders), rooms_(rooms), bodies_(graphics),
      paints_(graphics), figures_(graphics, shaders), plants_(graphics, shaders), structure_(graphics, shaders, rooms), falls_(graphics, shaders, rooms, water), rills_(graphics, shaders, rooms),
      shades_(graphics, rooms), returned_(graphics, rooms), shadows_(graphics, shaders, rooms), light_map_(graphics, shaders, rooms), mirror_(graphics, shaders, rooms, water), air_(graphics, shaders), sparks_(graphics, shaders),
      glows_(graphics, shaders), sunbeams_(graphics, shaders, rooms), shafts_(graphics, shaders, rooms), windows_(graphics, shaders, rooms), tall_windows_(graphics, shaders, rooms), distant_view_(graphics, shaders, rooms), rain_(graphics, shaders), snowfall_(graphics, shaders), doors_(graphics, shaders, rooms), hung_(graphics, shaders, rooms),
      standing_(graphics, shaders, rooms, air_, doors_, hung_, glows_) {}

void Scene::open(Quality quality) {
    quality_ = quality;
    stars_ = 0;
    flat_ = graphics_.add_surface(atlas.canvas_width(), atlas.canvas_height());
    roofs.open();
    paints_.open();
    water.open(atlas.part);
    bodies_.open(is_full(quality));
    figures_.open(quality);
    snowfall_.open(quality);
    returned_.open(quality);
    shadows_.open(quality, atlas);
    light_map_.open(quality, FloorPair::size(atlas));
    structure_.open(quality, atlas);
}

bool Scene::prepare(const Size& size) {
    if (structure_.prepare(atlas)) return true;
    const bool is_wet = rooms_.floor() == 0;  // It only rains in front of the castle.
    if (is_wet && rills_.prepare()) return true;
    if (is_full(quality_)) return false;
    plants_.begin();
    plants_.draw_for({density_of(camera, size), size.height, is_wet ? 1.0f : 0.0f, rooms_.floor(), rooms_.level().snows()});
    return plants_.prepare(kAllPlants);
}

void Scene::draw_plants_for(bool rain) {
    if (!is_full(quality_)) plants_.draw_for({density_of(camera, size_), size_.height, rain ? 1.0f : 0.0f, rooms_.floor(), rooms_.level().snows()});
}

// Which pictures of them it shows. The forest around the title has all of them.
PlantSet Scene::plants_in(const Contents& contents) const {
    PlantSet all = contents.behind.draw ? kAllPlants : kNoPlants;
    rooms_.each([&](const RoomModel& room) { all |= room.props.plants; });
    for (const Stand& stand : contents.stands) {
        if (stand.cell.width > 0) all |= bodies_.plants_of(stand);
    }
    return all;
}

void Scene::refine(float fine) {
    atlas.fine = fine;
    graphics_.set_detail(flat_, {fine, fine});
}

void Scene::set_size(const Size& size) {
    if (!canvas_ || size != size_) {
        if (canvas_) graphics_.remove_texture(canvas_);
        size_ = size;
        canvas_ = graphics_.add_surface(size_.width, size_.height);
        graphics_.set_fleeting(canvas_, true);
        mirror_.open(quality_, camera, size_.height);
    }
    graphics_.set_bright(canvas_, shaders_.are_bright());
}

void Scene::close() {
    if (flat_) graphics_.remove_texture(flat_);
    if (canvas_) graphics_.remove_texture(canvas_);
    flat_ = canvas_ = 0;
    roofs.close();
    paints_.close();
    water.close();
    bodies_.close();
    doors_.close();
    hung_.close();
    figures_.close();
    plants_.close();
    structure_.close();
    falls_.close();
    rills_.close();
    windows_.close();
    shafts_.close();
    tall_windows_.close();
    distant_view_.close();
    standing_.close();
    shades_.close();
    returned_.close();
    shadows_.close();
    light_map_.close();
    mirror_.close();
}

void Scene::begin(double x, double y, int passed) {
    passed_ = passed;
    camera.look_at(x, y);
    atlas.look_at(x, y);
    water.begin(atlas, rooms_.version());
    structure_.begin();
    plants_.begin();
    doors_.update(passed);
    hung_.begin(passed);
    graphics_.set_target(flat_);
    graphics_.clear(0);
    graphics_.reset_target();
}

void Scene::begin_flat(Atlas::Place place) {
    graphics_.set_target(flat_);
    atlas.use(graphics_, place);
    graphics_.set_blend_factors(5, 6, 2, 6);  // so that alpha says how much of the floor is there
}

void Scene::clear_flat(Atlas::Place place) {
    atlas.use(graphics_, place);
    graphics_.set_blend_factors(1, 1, 1, 1);
    const Area area = atlas.area(place);
    put_picture(graphics_, graphics_.plain().texture, {atlas.x, atlas.y, atlas.x + static_cast<float>(area.width), atlas.y + static_cast<float>(area.height)});
    graphics_.set_blend_factors(5, 6, 2, 6);
}

// For what lies over the whole picture.
void Scene::look_at_all() {
    graphics_.set_view(0, 0, static_cast<float>(camera.width()), static_cast<float>(camera.height()), {0, 0, size_.width, size_.height});
}

void Scene::look_at_room() {
    graphics_.set_matrix(Graphics::kView, camera.ground());
    graphics_.set_matrix(Graphics::kProjection, camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 6, 1, 2);  // alpha keeps the rows of the picture
}

const RoomModel* Scene::room_of_player(const Contents& contents) const { return contents.has_link ? rooms_.room_at(contents.link_x, contents.link_y) : nullptr; }

// Everything that several pictures of the same step have in common
void Scene::lay(const Frame& frame, const Contents& contents) {
    if (!contents.same_flat) finish_flat(contents);
    figures_.draw(contents.stands, camera, contents.lighting.mood().ambient);
    if (contents.has_link) trail_.follow(contents.link_x, contents.link_y, contents.time);
    else trail_.clear();
    const RoomModel* const his = room_of_player(contents);
    if (contents.has_link && (contents.lighting.rain() || (his && his->keeps() > 0))) prints_.follow(contents.link_x, contents.link_y, contents.time);
    else prints_.clear();
    // A picture that stays does not keep the light of lightning.
    if (!is_full(quality_)) {
        plants_.draw_for({frame.density, contents.rows > 0 ? contents.rows : size_.height, contents.lighting.wet(), rooms_.floor(), contents.lighting.snows()});
        plants_.draw(plants_in(contents));
    }
    falls_.update(contents.falls);
    shades_.begin(false);
    returned_.begin(contents.lighting, atlas.above, passed_);
    if (!contents.same_flat) structure_.draw(frame, roofs);
    water.draw();
}

int Scene::draw(const Contents& contents) {
    const Graphics::Settings before = graphics_.settings();
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_blending(true);
    const Frame frame{camera, atlas, contents.lighting, contents.stage, contents.stands, bodies_, figures_, plants_, shades_, shadows_.lamp_shade(), shadows_.fire_shadows(), shadows_, returned_, flat_,
                      density_of(camera, size_), static_cast<float>(contents.time % 100000) - contents.early, contents.link_x, contents.link_y, contents.link_x - contents.left_x,
                      contents.link_y - contents.left_y, contents.has_link, trail_, contents.kinds, rooms_.floor(), &falls_, contents.last};
    doors_.look_back(contents.early);
    if (contents.again) passed_ = 0, figures_.follow(contents.stands);
    else lay(frame, contents);
    const RoomModel* const his = room_of_player(contents);
    constexpr double kDry = 0.76, kSnowy = 1.1;  // sand and dust fall back into the print of a foot, and snow breaks around it
    shadows_.draw(frame, structure_, prints_, contents.lighting.rain() ? 1 : his && his->snows ? kSnowy : kDry);
    glows_.begin(is_full(quality_) ? &shadows_ : nullptr);
    if (light_map_.canvas()) light_map_.draw(frame, shadows_, water);
    // In the light quality puddles only show the far castle, and none of them while one sees the real one.
    if (mirror_.canvas() && (is_full(quality_) ? has_mirrors(contents.lighting) : contents.stage.castle > 0 && camera.low() < 0.5)) mirror_.draw(frame);
    else mirror_.leave();

    const std::vector<Particle>& particles = contents.flying ? *contents.flying : contents.effects.particles();
    if (is_full(quality_)) water.follow(particles);
    if (contents.grove) contents.grove->begin(frame, contents.air);
    graphics_.set_target(canvas_);
    if (contents.behind.draw) {
        draw_rows(frame);
        contents.behind.draw(contents.behind.self);
    } else {
        draw_back(frame, contents.sky);
    }
    air_.begin(frame, particles, contents.effects.shown(), contents.effects.pieces(), is_full(quality_) ? &water : nullptr);
    standing_.begin(frame, {&structure_, &shadows_, light_map_.canvas(), contents.grove});
    draw_floors(frame, contents);
    rain_.draw(frame, contents.rain ? *contents.rain : contents.effects.storm().rain());
    if (contents.lighting.snows()) snowfall_.draw(frame);
    graphics_.reset_target();
    graphics_.set_settings(before);
    return canvas_;
}

int Scene::draw_stair(Stairwell& stairwell, int64_t time) {
    const Graphics::Settings before = graphics_.settings();
    const TiltedCamera& seen = stairwell.camera();
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_blending(true);
    figures_.draw(stairwell.stands(), seen, stairwell.lighting().mood().ambient);
    trail_.clear();
    prints_.clear();
    const Density density = density_of(seen, size_);
    const Frame frame{seen, atlas, stairwell.lighting(), stairwell.stage(), stairwell.stands(), bodies_, figures_, plants_, shades_, shadows_.lamp_shade(), shadows_.fire_shadows(), shadows_, returned_, flat_, density,
                      static_cast<float>(time % 100000), 0, 0, 0, 0, false, trail_};
    shades_.begin(true);
    returned_.leave();
    graphics_.set_target(canvas_);
    stairwell.draw(frame);
    air_.begin(frame, {}, {}, {});
    standing_.begin(frame, {});
    standing_.draw(frame, kLevelUpper, RoomModels::kPlain, {});
    glows_.draw(frame, Glows::kInAir);
    graphics_.reset_target();
    graphics_.set_settings(before);
    return canvas_;
}

// Whether anything in the picture shows what stands on it: water, puddles or a polished floor.
bool Scene::has_mirrors(const Lighting& lighting) const {
    bool found = lighting.rain();
    rooms_.each([&](const RoomModel& room) {
        found = found || lighting.room(room.index).mood.polish > 0 || water.liquid_of(room, false) != Liquid::kNone ||
            water.liquid_of(room, true) != Liquid::kNone;
    });
    return found;
}

// Wall lights, switches and the like belong to the flat picture of their floor. Below lie the ceilings and the pictures of solid things.
void Scene::finish_flat(const Contents& contents) {
    for (const bool upper : {false, true}) {
        begin_flat(upper ? Atlas::kUpper : Atlas::kLower);
        for (const Stand& stand : contents.stands) {
            if (!stand.is_painted() || stand.hung || (stand.level == kLevelUpper) != upper) continue;
            graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
            structure_.leave(upper ? Atlas::kUpper : Atlas::kLower, graphics_.extent_of(stand.drawing).part);
        }
        if (upper) {
            bodies_.enter(rooms_.floor(), contents.lighting.snows(), contents.time);
            structure_.lay(contents.stands, bodies_, camera);
            hung_.lay(contents.stands, atlas, structure_);
            roofs.lay();
            paints_.lay();
            if (contents.screens.draw) contents.screens.draw(contents.screens.self);
        }
        end_flat();
    }
}

// It covers as much of what lies below as its alpha says. The game's own shader darkens this like the floor, where a room is dark.
void Scene::lay_ground(bool upper) {
    graphics_.set_blend_factors(2, 6, 1, 2);
    rooms_.each([&](const RoomModel& room) {
        const GroundModel& ground = room.ground[upper];
        if (!ground.paint || ground.shown <= 0) return;
        const uint32_t much = 0x01010101u * static_cast<uint32_t>(std::lround(ground.shown * 255));
        const float left = static_cast<float>(room.left), right = static_cast<float>(room.right), high = static_cast<float>(room.bottom - room.top);
        const float from = static_cast<float>(ground.rows.top), to = static_cast<float>(ground.rows.bottom), top = static_cast<float>(room.top) + from, bottom = static_cast<float>(room.top) + to;
        Vertex* const corner = graphics_.quads(1, ground.paint);
        corner[0] = {left, top, much, 0, from / high};
        corner[1] = {right, top, much, 1, from / high};
        corner[2] = {right, bottom, much, 1, to / high};
        corner[3] = {left, bottom, much, 0, to / high};
    });
    graphics_.set_blend_factors(5, 6, 2, 6);
}

void Scene::lay_doors(bool upper) { doors_.lay(atlas, structure_, upper); }

// What is seen where there is no room: a soft glow, or the night sky.
void Scene::draw_back(const Frame& frame, bool sky) {
    const Rectangle all{0, 0, static_cast<float>(camera.width()), static_cast<float>(camera.height())};
    look_at_all();
    graphics_.set_blending(false);
    graphics_.set_shader(shaders_[ShaderSet::kBack]);
    Look(graphics_, shaders_, frame).put_back();
    put_picture(graphics_, graphics_.plain().texture, all, 16);
    graphics_.set_blending(true);
    if (!sky && distant_view_.draw(frame) && shaders_.has(ShaderSet::kRooms)) {
        draw_dark();
        mark_rooms(frame);
    }
    look_at_all();
    const float pace = 0.05f * static_cast<float>(passed_);
    stars_ = std::clamp(sky ? 1.0f : 0.0f, stars_ - pace, stars_ + pace);
    if (sky && stars_ > 0 && !shaders_.has(ShaderSet::kStars) && distant_view_.draw(frame, stars_)) look_at_all();  // a few clouds between those stars
    if (stars_ > 0 && shaders_.has(ShaderSet::kStars)) {
        graphics_.set_blend_factors(2, 2, 1, 2);
        graphics_.set_shader(shaders_[ShaderSet::kStars]);
        // In pictures of the game, also around that
        const TiltedCamera::Sides& more = camera.sides();
        const auto across = [](double pixels) { return static_cast<float>(pixels / kWidth); };
        const auto down = [](double pixels) { return static_cast<float>(pixels / kHeight); };
        put(graphics_, "Sky", {across(camera.x + more.left), down(camera.y + more.top), frame.time, stars_});
        put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
        put_part(graphics_, graphics_.plain().texture, all, {across(-more.left), down(-more.top), 1 + across(more.right), 1 + down(more.bottom)});
    }
    graphics_.set_shader(-1);
}

// Where somebody else draws what lies behind the floor: the rows of the picture for the lens, as far as there is a floor. It leaves the view that
// covers the picture.
void Scene::draw_rows(const Frame& frame) {
    look_at_all();
    const float wide = static_cast<float>(camera.width()), high = static_cast<float>(camera.height());
    const float top = std::clamp(static_cast<float>(camera.project(camera.x + camera.width() / 2, camera.north(), 0).y) / high, 0.0f, 1.0f);
    graphics_.set_blending(false);
    graphics_.set_shader(shaders_[ShaderSet::kBack]);
    put(graphics_, "Back", frame.lighting.mood().back);
    put(graphics_, "Far", {0, 0, 0, 0});
    put_part(graphics_, graphics_.plain().texture, {0, top * high, wide, high}, {0, top, 1, 1});
    graphics_.set_blending(true);
    graphics_.set_shader(-1);
}

// The black shape of a room that is not there yet, or not any more (RoomModel::dark), and what is below the edge of one while the land around that comes
// and goes. Its parts lie over each other, so it is laid into alpha first, and then all of it takes the same part of what lies around the rooms away.
void Scene::draw_dark() {
    constexpr int kZero = 1, kInverseAlphaThere = 8;  // GameMaker's numbers
    const Rectangle all{0, 0, static_cast<float>(camera.width()), static_cast<float>(camera.height())};
    rooms_.each_model([&](const RoomModel& room) {
        const float over = room.ways[Relief::kOverEdge];
        const bool only_edge = room.present > 0, has_land = room.uplands != TiltedCamera::Sides();
        const float much = !only_edge ? room.dark : has_land && over > 0 && over < 1 ? 1.0f : 0.0f;
        if (much <= 0) return;
        look_at_all();
        graphics_.set_shader(-1);
        graphics_.set_blending(false);
        graphics_.set_colour_writes(false, false, false, true);
        put_part(graphics_, graphics_.plain().texture, all, {0, 0, 1, 1}, 0);
        look_at_room();
        graphics_.set_shader(shaders_[ShaderSet::kRooms]);
        put(graphics_, "Stands", {0, 0, 0});
        put(graphics_, "Mark", {0, much, kHalfThere});
        for (const Relief::Part& part : room.relief.parts) {
            const bool is_way = part.pass == Relief::kWays;
            if (only_edge ? is_way && part.side == Relief::kOverEdge : !is_way || room.ways[part.side] > 0) {
                graphics_.draw_mesh(room.relief_mesh, part.first, part.count, graphics_.plain().texture);
            }
        }
        look_at_all();
        graphics_.set_shader(-1);
        graphics_.set_blending(true);
        graphics_.set_colour_writes(true, true, true, true);
        graphics_.set_blend_factors(kZero, kInverseAlphaThere, kZero, kZero);
        put_part(graphics_, graphics_.plain().texture, all, {0, 0, 1, 1}, 0);
        graphics_.set_blend_factors(2, 6, 1, 2);
    });
}

// What lies around them is blurred by the lens, as far as no room is before it.
void Scene::mark_rooms(const Frame& frame) {
    look_at_room();
    graphics_.set_blending(false);
    graphics_.set_colour_writes(false, false, false, true);
    graphics_.set_shader(shaders_[ShaderSet::kRooms]);
    put(graphics_, "Stands", {0, 0, 0});
    const bool shows_ends = camera.sides() != TiltedCamera::Sides();
    for (int pass = Relief::kLowerRim; pass <= Relief::kWays; pass++) {
        const bool may_end = shows_ends && pass == Relief::kWays;
        put(graphics_, "Mark", {1, 0, may_end ? kHalfThere : 0});
        rooms_.each_part(static_cast<Relief::Pass>(pass), camera.north() - kAbove, camera.south() + kBelow, [&](const RoomModel& room, const Relief::Part& part) {
            if (!may_end || room.ways[part.side] > 0.5f) graphics_.draw_mesh(room.relief_mesh, part.first, part.count, graphics_.plain().texture);
        });
    }
    put(graphics_, "Mark", {1, 0, 0});
    doors_.draw_openings(frame);
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_blending(true);
}

// From the lower floor to the ceiling.
void Scene::draw_floors(const Frame& frame, const Contents& contents) {
    constexpr Standing::Groups kNothing;
    water.draw_lava(frame);
    standing_.draw_masses(frame);
    if (!contents.sky) drape(frame, Relief::kLowerRim, Relief::kLower);
    if (contents.on_lower.draw) contents.on_lower.draw(contents.on_lower.self);
    standing_.draw_on_faces(frame, false);
    glows_.draw(frame, Glows::kOnLowerFloor);
    frame.lighting.screens.draw(graphics_, shaders_, camera, kLowerFloor);
    standing_.draw(frame, kLevelLower, RoomModels::kPlain, {Props::kOnLower, Props::kOnLower});
    standing_.draw(frame, kLevelAboveLower, RoomModels::kPlain, kNothing);

    drape(frame, Relief::kUpperRim, Relief::kUpper);
    if (contents.grove) contents.grove->draw_ground(frame);
    look_at_room();
    rills_.draw(frame);
    windows_.draw(frame);
    tall_windows_.draw(frame, false);
    standing_.draw_on_faces(frame, true);
    glows_.draw(frame, Glows::kOnUpperFloor);
    frame.lighting.screens.draw(graphics_, shaders_, camera, 0);
    draw_mist(frame);
    draw_fireworks(frame, true);
    draw_falls(frame, Falls::kAtUpper);
    bool has_tall = false;
    rooms_.each([&](const RoomModel& room) { has_tall = has_tall || room.relief.tall; });
    if (has_tall) {
        // In front of walls that rise from the lower floor, and behind the frames of their doors
        standing_.draw(frame, kLevelLower, RoomModels::kTall, {Props::kOnLower, Props::kReachingUp});
        standing_.draw(frame, kLevelAboveLower, RoomModels::kTall, kNothing);
        drape(frame, Relief::kBetween, Relief::kBetween);
    }
    standing_.draw(frame, kLevelUpper, RoomModels::kPlain, {Props::kReachingUp, Props::kOnUpper});
    standing_.draw_hidden(frame);

    drape(frame, Relief::kHigher, Relief::kHigher);
    standing_.draw(frame, kLevelAboveUpper, RoomModels::kEvery, kNothing);

    // Between two rooms one sees no more of these, but around the game's picture they stay.
    drape(frame, Relief::kRoof, rooms_.count() == 1 || camera.sides() != TiltedCamera::Sides() ? Relief::kWays : Relief::kRoof);
    draw_falls(frame, Falls::kOverEdge);
    draw_storeys(frame);
    sunbeams_.draw(frame);
    glows_.draw(frame, Glows::kInAir);
    standing_.draw(frame, kLevelHighest, RoomModels::kEvery, kNothing);
    draw_fireworks(frame, false);
}

// What rises over the walls, what hangs there, and the light that falls in through tall windows
void Scene::draw_storeys(const Frame& frame) {
    standing_.draw_storeys(frame);
    tall_windows_.draw(frame, true);
    standing_.draw_on_walls(frame);
    shafts_.draw(frame);
}

// --- Relief ----------------------------------------------------------------------------------------------------------

// Lays the flat pictures over the rooms, from one pass to another.
void Scene::drape(const Frame& frame, Relief::Pass first, Relief::Pass last) {
    const double top = camera.north() - kAbove, bottom = camera.south() + kBelow;
    const Look look(graphics_, shaders_, frame);
    bool begun = false;
    // The rims of all rooms come first: during a room change each lies under the other room.
    for (int number = first; number <= last; number++) {
        const Relief::Pass pass = static_cast<Relief::Pass>(number);
        if (!rooms_.has_part(pass, top, bottom)) continue;
        if (!begun) {
            look_at_room();
            graphics_.set_shader(shaders_[ShaderSet::kRelief]);
            look.put_matter();
            look.put_wind();
            look.put_patterns();
            put_texture(graphics_, "Shadow", shadows_.canvas(), Graphics::kFiltered);
            shadows_.put_prints();
            put_texture(graphics_, "Light", light_map_.canvas(), Graphics::kFiltered);
            put_texture(graphics_, "Mirror", mirror_.canvas(), Graphics::kFiltered);
            put_texture(graphics_, "Water", water.canvas(), Graphics::kFiltered);
        }
        begun = true;
        const Atlas::Place place = place_of(pass);
        const bool upper = place != Atlas::kLower;
        look.put_flat(place, frame.density);
        structure_.put(atlas, place);
        put(graphics_, "OnWater", water.mapping(upper ? Water::kOnUpper : Water::kOnLower).numbers);
        water.put_waves(upper);
        put(graphics_, "Castle", frame.stage.castle > 0 ? static_cast<float>(std::max(1 - 2 * camera.low(), 0.0)) : 0.0f);
        // Where all light and shade of a floor is, and how high it lies
        const auto put_floor = [&](bool is_upper) {
            look.put_lamps(is_upper ? Lamps::kUpper : Lamps::kLower);
            put(graphics_, "OnFloor", shadows_.mapping(atlas, is_upper).numbers);
            put(graphics_, "Screen", {1 / static_cast<float>(size_.width), 1 / static_cast<float>(size_.height), is_upper ? 1.0f : 0.0f, is_upper ? 0 : kLowerFloor});
            put(graphics_, "Floor", is_upper ? 0 : kLowerFloor);
            if (!is_full(quality_)) light_map_.put_walls(shadows_, is_upper);
        };
        put_floor(upper);
        bool is_foot = false;
        const RoomModel* before = nullptr;
        float lit = 1, gone = 0;
        rooms_.each_part(pass, top, bottom, [&](const RoomModel& room, const Relief::Part& part) {
            const float way = pass == Relief::kWays ? room.ways[part.side] : 1;
            if (way <= 0) return;
            // Ways lie in the dark before they are gone. What lies over the edge of a room lets that be seen.
            const bool is_over = pass == Relief::kWays && part.side == Relief::kOverEdge;
            const float light = is_over ? 1 : way;
            const bool is_other = &room != before, turns = is_foot != (part.layer == Relief::kFoot);
            if (is_other) drape_room(frame, room, pass), lit = 1;
            if (light != lit) look.put_room(frame.lighting.room(room.index), room.present * light);
            if (const float goes = is_over ? 1 - way : 0; goes != gone) put(graphics_, "Gone", gone = goes);
            if (turns) is_foot = !is_foot, put_floor(upper && !is_foot);
            if (is_other || turns) shades_.put(room, upper && !is_foot);
            before = &room;
            lit = light;
            put(graphics_, "Level", part.layer == Relief::kLevel ? 1.0f : 0.0f);
            graphics_.draw_mesh(room.relief_mesh, part.first, part.count, flat_);
        });
        if (gone > 0) put(graphics_, "Gone", 0);
    }
    if (!begun) return;
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

// What the shader of the relief has to know of a room.
void Scene::drape_room(const Frame& frame, const RoomModel& room, Relief::Pass pass) {
    const Look look(graphics_, shaders_, frame);
    const Lighting::Room& light = frame.lighting.room(room.index);
    const bool is_floor = pass <= Relief::kUpper;  // where water can be
    const LiquidLook& liquid = is_floor ? water.look_in(room, pass > Relief::kLower) : look_of(Liquid::kNone, room.floor, room.place.is_outdoors);
    const Roofs::Place roof = roofs.place_of(room);
    look.put_room(light, room.present);
    look.put_ways(room);
    put(graphics_, "Fall", {light.main.fall.across, light.main.fall.down});
    put(graphics_, "Roof", {roof.x, roof.y});
    const WallGrowth growth = wall_growth(room.relief.wall_kind);
    put(graphics_, "Growth", {growth.red, growth.green, growth.blue, growth.much});
    put(graphics_, "Laid", {growth.low ? 1.0f : 0.0f, has_pebbles(room.relief.wall_kind) ? 1.0f : 0.0f});
    put(graphics_, "Rough", wall_roughness(room.relief.wall_kind));
    put(graphics_, "Crag", is_crag(room.relief.wall_kind) ? (room.place.is_outdoors ? kSunnyRock : 1.0f) : 0.0f);
    put(graphics_, "Wet", {liquid.on, light.mood.polish, frame.time, light.open});
    look.put_polish(room, pass > Relief::kLower);
    put(graphics_, "Deep", liquid.deep);
    put(graphics_, "Shallow", liquid.shallow);
    put(graphics_, "Web", liquid.web);
    put(graphics_, "Stream", liquid.stream);
    put(graphics_, "Takes", liquid.takes);
    put(graphics_, "Ground", liquid.ground);
    // Without the sun the net on its bed is faint. The best qualities find out by themselves how much light falls straight on it.
    const float net = !is_full(quality_) && room.evening ? 0.7f : 1.0f;
    put(graphics_, "Lit", {liquid.lit[0] * net, liquid.lit[1], liquid.lit[2], liquid.lit[3]});
    put(graphics_, "Ice", room.snows ? 1.0f : 0.0f);
    const bool has_lava = room.lava.right > room.lava.left;
    const Water::Place floor = place_of(pass) == Atlas::kLower ? Water::kOnLower : Water::kOnUpper;
    put(graphics_, "Lava", has_lava ? water.mapping(Water::kLava).numbers[0] - water.mapping(floor).numbers[0] : 0.0f);
    if (!shaders_.are_bright()) return;
    // Below the stage of the arcade: hers and his (NovaArcade_DrawPlates)
    constexpr float kLeft = 218, kTop = 362, kRight = 293, kLow = 398;
    const float x = static_cast<float>(room.left), y = static_cast<float>(room.top);
    if (light.is_arcade) put(graphics_, "Plates", {x + kLeft, y + kTop, x + kRight, y + kLow});
    else put(graphics_, "Plates", {0, 0, 0, 0});
}

void Scene::draw_falls(const Frame& frame, Falls::Part part) {
    look_at_room();
    falls_.draw(frame, part);
    graphics_.set_filter(false);
}

// --- In the air ------------------------------------------------------------------------------------------------------

// Those over the village. Its water shows them as it shows everything else, but for the qualities in which it does not.
void Scene::draw_fireworks(const Frame& frame, bool in_water) {
    if (frame.lighting.over_roofs().is_empty() || (in_water && is_full(quality_))) return;
    look_at_all();
    sparks_.draw_over_roofs(frame, in_water ? FireworksDrawing::kOnWater : FireworksDrawing::kInAir, rooms_, !is_full(quality_));
    graphics_.set_blend_mode(0);
}

// Where rain falls on the ground.
void Scene::draw_mist(const Frame& frame) {
    if (!frame.lighting.rain()) return;
    constexpr double kAround = 24, kEverywhere = -10000, kDeep = 512;
    rooms_.each([&](const RoomModel& room) {
        if (!frame.lighting.room(room.index).rain) return;
        double land = room.bottom;
        for (const Relief::Part& part : room.relief.parts) {
            if (part.pass == Relief::kUpper) land = std::min(land, static_cast<double>(part.top));
        }
        const double north = std::max({land, static_cast<double>(room.top), camera.north() - kAround}), from = land > room.top + 1 ? land : kEverywhere;
        // Around the first floor the land goes on (valley.h).
        const Rectangle all = room.with_land(camera.is_low());
        const double south = std::min<double>(all.bottom, camera.south() + kAround);
        // In parts, because the light of lamps is worked out for so many places in each of them.
        const auto draw = [&](double left, double right, const RainDrawing::Begin& begin) {
            for (double top = north; top < south; top += kDeep) {
                rain_.draw_mist(frame, {static_cast<float>(left), static_cast<float>(top), static_cast<float>(right), static_cast<float>(std::min(top + kDeep, south))}, begin);
            }
        };
        const double left = all.left, right = all.right, west = camera.x - kAround, east = camera.x + camera.width() + kAround;
        if (room.floor > 0 || room.land.left <= 0) return draw(std::max(left, west), std::min(right, east), {from});
        // Beside the first floor there is none on the castle's wall.
        const double middle = (room.left + room.right) / 2;
        const auto beside = [&](double edge, double inwards) { return RainDrawing::Begin{room.top > KeptFloor::kTop ? kEverywhere : Valley::wall_line(edge), edge, inwards}; };
        draw(std::min(camera.west(), west), middle, beside(left, 1));
        draw(middle, std::max(camera.east(), east), beside(right, -1));
    });
}

}  // namespace beyond
