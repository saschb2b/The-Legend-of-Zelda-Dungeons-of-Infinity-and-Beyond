#include "view/scene.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/hall.h"
#include "view/closed_walls.h"
#include "view/hour_look.h"
#include "view/in_depth.h"
#include "view/kept_floor.h"
#include "view/near_walls.h"
#include "view/last_roof.h"
#include "view/shader_tools.h"
#include "view/valley.h"
#include "view/wall_styles.h"
#include "view/window_uniforms.h"

namespace beyond {

namespace {
constexpr double kAbove = 46, kBelow = 40;  // so far beyond the picture a room can still be seen in it: in the north the rock around lava
constexpr float kSunnyRock = 1.55f;         // The game draws cliffs under the open sky as if the sun lay on them.
constexpr float kHalfThere = 0.175f;        // with so much light a corner of a relief is half there (relief_shaders.h)

// The two faces of the wall catch less light where they meet. Behind the solid middle neither room needs drawing.
constexpr float kStone = 3.5f;
void shade_wall(Graphics& graphics, const TiltedCamera& camera, const RoomSlide& slide, double gone) {
    constexpr float kReach = 12;
    const bool across = slide.across != 0;
    const float wide = static_cast<float>(camera.width()), high = static_cast<float>(camera.height());
    const float length = across ? wide : high;
    const float edge = length * static_cast<float>(slide.edge(camera, gone));
    const float part = std::min({1.0f, edge / kReach, (length - edge) / kReach});
    const Graphics::Settings before = graphics.settings();
    graphics.set_shader(-1);
    graphics.set_blend_mode(0);
    graphics.set_colour_writes(true, true, true, false);
    const Graphics::Plain plain = graphics.plain();
    Vertex* point = graphics.quads(6, plain.texture);
    const auto put_edge = [&](float offset, float along, float dark) {
        const float at = edge + offset;
        const uint32_t colour = (static_cast<uint32_t>(std::lround(255 * part * dark)) << 24) | (offset == 0 ? 0x080809u : 0x0b0c0fu);
        *point++ = {across ? at : along * wide, across ? along * high : at, colour, plain.u, plain.v};
    };
    for (float side : {-1.0f, 1.0f}) {
        constexpr float offsets[] = {0, kStone, 7, kReach}, shades[] = {1, 1, 0.32f, 0};
        for (int i = 0; i < 3; i++) {
            put_edge(side * offsets[i], 0, shades[i]);
            put_edge(side * offsets[i], 1, shades[i]);
            put_edge(side * offsets[i + 1], 1, shades[i + 1]);
            put_edge(side * offsets[i + 1], 0, shades[i + 1]);
        }
    }
    graphics.set_settings(before);
}

// The dark around a closed room (Scene::put_dark). Around one that the game keeps dark there is hardly any light in it.
float left_around(const Frame& frame, const RoomModel& room) { return 0.12f + 0.88f * std::clamp(frame.lighting.room(room.index).open, 0.0f, 1.0f); }
Colour dark_around(const Frame& frame, const RoomModel& room) { return frame.lighting.mood().back * (0.16f * left_around(frame, room)); }
}

Scene::Scene(Graphics& graphics, ShaderSet& shaders, const RoomModels& rooms)
    : roofs(graphics, rooms), water(graphics, shaders, rooms), graphics_(graphics), shaders_(shaders), rooms_(rooms), bodies_(graphics), near_ground_(graphics),
      paints_(graphics), figures_(graphics, shaders), plants_(graphics, shaders), structure_(graphics, shaders, rooms), falls_(graphics, shaders, rooms, water), rills_(graphics, shaders, rooms), fairy_pool_(graphics, shaders, rooms),
      shades_(graphics, rooms), returned_(graphics, rooms), shadows_(graphics, shaders, rooms), light_map_(graphics, shaders, rooms), mirror_(graphics, shaders, rooms, water), air_(graphics, shaders), broken_(graphics, rooms), sparks_(graphics, shaders),
      glows_(graphics, shaders), sunbeams_(graphics, shaders, rooms), shafts_(graphics, shaders, rooms), windows_(graphics, shaders, rooms), tall_windows_(graphics, shaders, rooms), distant_view_(graphics, shaders, rooms), rain_(graphics, shaders), snowfall_(graphics, shaders), doors_(graphics, shaders, rooms), hung_things_(graphics, rooms), hung_(graphics, shaders, rooms, hung_things_), soot_(graphics, shaders, rooms),
      ground_fog_(graphics, shaders, rooms), standing_(graphics, shaders, rooms, air_, broken_, doors_, hung_, hung_things_, glows_, ground_fog_) {}

Scene::~Scene() = default;

void Scene::open(Quality quality) {
    quality_ = quality;
    stars_ = 0;
    flat_ = graphics_.add_surface(atlas.canvas_width(), atlas.canvas_height());
    laid_ = atlas.part;
    roofs.open();
    water.open(atlas.part);
    paints_.open();
    bodies_.open(is_full(quality));
    figures_.open(quality);
    snowfall_.open(quality);
    returned_.open(quality, atlas);
    shadows_.open(quality, atlas);
    light_map_.open(quality, FloorPair::size(atlas));
    structure_.open(quality, atlas);
    ground_fog_.open(quality);
}

bool Scene::prepare(const Size& size) {
    if (structure_.prepare(atlas)) return true;
    const bool is_wet = rooms_.floor() == 0;  // It only rains in front of the castle.
    if (is_wet && rills_.prepare()) return true;
    if (is_full(quality_)) return false;
    plants_.begin();
    plants_.draw_for({density_of(camera, size), size.height, is_wet ? 1.0f : 0.0f, rooms_.floor(), rooms_.level().snows(), rooms_.level().season()});
    return plants_.prepare(kAllPlants);
}

void Scene::draw_plants_for(bool rain) {
    if (!is_full(quality_)) plants_.draw_for({density_of(camera, size_), size_.height, rain ? 1.0f : 0.0f, rooms_.floor(), rooms_.level().snows(), rooms_.level().season()});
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

void Scene::set_size(const Size& size, bool around) {
    if (!canvas_ || size != size_ || around != (depths_ > 0)) {
        if (canvas_) graphics_.remove_texture(canvas_);
        size_ = size;
        canvas_ = graphics_.add_surface(size_.width, size_.height);
        graphics_.set_fleeting(canvas_, true);
        depths_ = around ? graphics_.add_depth(canvas_) : 0;
        // It keeps this size as long as the canvas is there, also while the camera of the title comes nearer.
        const double wide = around ? static_cast<double>(kHeight) * size_.width / size_.height : camera.width();
        mirror_.open(quality_, static_cast<int>(std::lround(wide)), static_cast<int>(std::lround(camera.height())), size_.height, around);
    }
    graphics_.set_bright(canvas_, shaders_.are_bright());
}

void Scene::close() {
    last_roof_.reset();
    crown_.reset();
    if (flat_) graphics_.remove_texture(flat_);
    if (canvas_) graphics_.remove_texture(canvas_);
    flat_ = canvas_ = depths_ = 0;
    lays_anew_ = false;
    roofs.close();
    paints_.close();
    water.close();
    bodies_.close();
    doors_.close();
    hung_.close();
    hung_things_.close();
    soot_.close();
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
    broken_.close();
    shades_.close();
    returned_.close();
    shadows_.close();
    light_map_.close();
    mirror_.close();
}

void Scene::begin(double x, double y, int passed) {
    if (atlas.is_around) atlas.show_beside(camera.sides());
    camera.look_at(x, y);
    atlas.look_at(x, y);
    begin_all(passed);
}

void Scene::begin_around(const Rectangle& part, const Size& flat, double x, double y, double at_x, double at_y, int passed) {
    if (!atlas.is_tall() && (!atlas.is_around || atlas.part != flat)) atlas.show_around(flat);
    camera.look_at(x, y);
    atlas.show(part, at_x, at_y);
    begin_all(passed);
}

// Each eye has flat pictures as large as it needs them, and everything that is as large as those. The rest stays, so another eye comes at once.
void Scene::fit_flat() {
    if (atlas.part == laid_) return;
    laid_ = atlas.part;
    graphics_.remove_texture(flat_);
    flat_ = graphics_.add_surface(atlas.canvas_width(), atlas.canvas_height());
    if (lays_anew_) graphics_.set_fleeting(flat_);
    water.close();
    water.open(atlas.part);
    returned_.resize(atlas);
    shadows_.resize(atlas);
    light_map_.close();
    light_map_.open(quality_, FloorPair::size(atlas));
    structure_.resize(atlas);
}

void Scene::prepare_roof(bool flight, bool behind) {
    // Prepare the next skyline a tower at a time, before the eye turns towards it.
    const int floor = rooms_.floor();
    if (floor == 12) {
        if (!last_roof_) last_roof_ = std::make_unique<LastRoof>(camera, false);
        last_roof_->build();
    } else if (floor == 13 && !flight && rooms_.current() && rooms_.current()->index == 0 && (quality_ != Quality::kSmallest || behind)) {
        if (!crown_) crown_ = std::make_unique<LastRoof>(camera, true);
        crown_->build();
    } else if (floor != 13 && stars_ == 0) {
        last_roof_.reset();
        crown_.reset();
    }
}

void Scene::begin_all(int passed) {
    fit_flat();
    passed_ = passed;
    water.begin(atlas, rooms_.version());
    fairy_pool_.lay(water);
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

void Scene::clear_flat(Atlas::Place place, const Rectangle& part) {
    atlas.use(graphics_, place);
    graphics_.set_blend_factors(1, 1, 1, 1);
    put_picture(graphics_, graphics_.plain().texture, part);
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

// Where they walk the grass lies, and soft ground keeps the prints of their feet.
void Scene::follow(const Contents& contents) {
    for (int number = 0; number < Heroes::kMost; number++) {
        Trail& trail = trails_[static_cast<size_t>(number)];
        Prints& prints = prints_[static_cast<size_t>(number)];
        const Heroes::Place* const hero = contents.heroes.find(number);
        const RoomModel* const his = hero ? rooms_.room_at(hero->x, hero->y) : nullptr;
        // What somebody has left who is in another half of the window now gets old without him.
        const bool is_elsewhere = !hero && !contents.heroes.empty();
        if (hero) trail.follow(hero->x, hero->y, contents.time);
        else if (is_elsewhere) trail.go_on(contents.time);
        else trail.clear();
        if (hero && (contents.lighting.rain() || (his && his->keeps() > 0))) prints.follow(hero->x, hero->y, contents.time);
        else if (is_elsewhere) prints.go_on(contents.time);
        else prints.clear();
    }
}

void Scene::take_ways(const Scene& other, int hero) {
    const size_t place = static_cast<size_t>(hero);
    trails_[place] = other.trails_[place];
    prints_[place] = other.prints_[place];
}

// Everything that several pictures of the same step have in common
void Scene::lay(const Frame& frame, const Contents& contents) {
    if (!contents.same_flat) finish_flat(contents);
    figures_.draw(contents.stands, camera, contents.lighting.mood().ambient, passed_, frame.density.across);
    follow(contents);
    ground_fog_.step(frame, contents.time, passed_, contents.effects.stirs());
    // A picture that stays does not keep the light of lightning.
    if (!is_full(quality_)) {
        plants_.draw_for({frame.density, contents.rows > 0 ? contents.rows : size_.height, contents.lighting.wet(), rooms_.floor(), contents.lighting.snows(), contents.lighting.season()});
        plants_.draw(plants_in(contents));
    }
    falls_.update(contents.falls);
    shades_.begin(false);
    returned_.begin(contents.lighting, atlas.above, passed_);
    if (!contents.same_flat) structure_.draw(frame, roofs);
    water.draw(!contents.same_flat && structure_.has_painted());
}

int Scene::draw(const Contents& contents) {
    // At a door the picture can contain more than one room. Look::put_sunlight may use a lantern's openings even when no sun falls in.
    bool open = is_full(quality_) && !contents.kinds;
    if (open) rooms_.each([&](const RoomModel& model) {
        const Lighting::Room& room = contents.lighting.room(model.index);
        if (!WindowUniforms(room.sunlight, room.below.sunlight, contents.lighting.rounds(room.index)).empty()) open = false;
    });
    shaders_.without_windows(open);
    const int result = draw_rooms(contents);
    shaders_.without_windows(false);
    return result;
}

int Scene::draw_rooms(const Contents& contents) {
    const Graphics::Settings before = graphics_.settings();
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_blending(true);
    const auto make_frame = [&](const std::vector<Stand>& stands) {
        return Frame{camera, atlas, contents.lighting, contents.stage, stands, bodies_, figures_, plants_, shades_, shadows_.lamp_shade(), shadows_.fire_shadows(), shadows_, returned_, flat_,
                     density_of(camera, size_), static_cast<float>(contents.time % 100000) - contents.early, contents.heroes, trails_, contents.kinds, rooms_.floor(), &falls_, contents.last, contents.broken, contents.pool, contents.ice};
    };
    const Frame frame = make_frame(contents.stands);
    doors_.look_back(contents.early);
    if (contents.again) passed_ = 0, figures_.follow(contents.stands);
    else lay(frame, contents);
    hung_things_.begin({atlas.x, atlas.y, atlas.x + static_cast<float>(atlas.part.width), atlas.y + static_cast<float>(atlas.part.height)}, contents.early);
    const RoomModel* const his = contents.heroes.empty() ? nullptr : rooms_.room_at(contents.heroes.first().x, contents.heroes.first().y);
    constexpr double kDry = 0.76, kSnowy = 1.1;  // sand and dust fall back into the print of a foot, and snow breaks around it
    shadows_.draw(frame, structure_, prints_, contents.lighting.rain() ? 1 : his && his->snows ? kSnowy : kDry, camera.is_around() ? &thinning_ : nullptr);
    glows_.begin(is_full(quality_) ? &shadows_ : nullptr);
    if (light_map_.canvas()) light_map_.draw(frame, shadows_, water);
    // In the light quality puddles only show the far castle, and none of them while one sees the real one.
    if (mirror_.canvas() && (is_full(quality_) ? has_mirrors(contents.lighting) : contents.stage.castle > 0 && camera.low() < 0.5) && mirror_.finds_water(frame)) mirror_.draw(frame, camera.is_around() ? &thinning_ : nullptr);
    else mirror_.leave();

    const std::vector<Particle>& particles = contents.flying ? *contents.flying : contents.effects.particles();
    if (is_full(quality_)) water.follow(particles);
    if (contents.grove) contents.grove->begin(frame, contents.air);
    graphics_.set_target(canvas_);
    has_cut_ = std::exchange(is_cut_, camera.is_around());
    if (has_cut_ && !is_cut_) put_cut(nullptr);
    if (camera.is_around()) {
        draw_around(frame, contents);
        graphics_.reset_target();
        graphics_.set_settings(before);
        return canvas_;
    }
    if (contents.behind.draw) {
        draw_rows(frame);
        contents.behind.draw(contents.behind.self);
    } else {
        draw_back(frame, contents);
    }
    const auto show = [&](const Frame& part, const RoomSlide* way, bool arriving) {
        air_.begin(part, particles, contents.effects.shown(), contents.effects.pieces(), is_full(quality_) ? &water : nullptr, way, arriving);
        broken_.begin(part, contents.early);
        standing_.begin(part, {&structure_, &shadows_, light_map_.canvas(), contents.grove});
        draw_floors(part, contents);
    };
    const RoomSlide& slide = contents.slide;
    if (slide.moves() && rooms_.current() && rooms_.next()) {
        const TiltedCamera whole = camera;
        const double at = slide.part(whole.x + whole.sides().left, whole.y + whole.sides().top);
        const double gone = slide.fades ? std::round(at) : at;
        std::vector<Stand> local;
        for (const bool next : {false, true}) {
            const Area clip = slide.clip(whole, size_.width, size_.height, next, gone, kStone);
            if (!clip.width || !clip.height) continue;
            const RoomModel* const room = next ? rooms_.next() : rooms_.current();
            camera = slide.eye(whole, next, gone, RoomModels::rim(*room));
            rooms_.show_only(room);
            graphics_.limit_view(clip);
            local.clear();
            for (const Stand& stand : contents.stands) {
                if (slide.enters(stand.x, stand.y) == next) local.push_back(stand);
            }
            show(make_frame(local), &slide, next);
        }
        graphics_.limit_view({});
        rooms_.show_only(nullptr);
        camera = whole;
        if (!slide.fades && gone > 0 && gone < 1) {
            look_at_all();
            shade_wall(graphics_, camera, slide, gone);
        }
    } else {
        show(frame, nullptr, false);
    }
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
    figures_.draw(stairwell.stands(), seen, stairwell.lighting().mood().ambient, 1, density_of(seen, size_).across);
    const Heroes nobody;  // on any ground
    for (Trail& trail : trails_) trail.clear();
    for (Prints& prints : prints_) prints.clear();
    ground_fog_.clear();
    const Density density = density_of(seen, size_);
    const Frame frame{seen, atlas, stairwell.lighting(), stairwell.stage(), stairwell.stands(), bodies_, figures_, plants_, shades_, shadows_.lamp_shade(), shadows_.fire_shadows(), shadows_, returned_, flat_, density,
                      static_cast<float>(time % 100000), nobody, trails_};
    shades_.begin(true);
    if (std::exchange(is_cut_, false)) put_cut(nullptr);
    returned_.leave();
    graphics_.set_target(canvas_);
    stairwell.draw(frame);
    air_.begin(frame, {}, {}, {});
    broken_.begin(frame, 0);  // What lies in the room that he comes from is not here.
    standing_.begin(frame, {});
    standing_.draw(frame, kLevelUpper, RoomModels::kPlain, {});
    glows_.draw(frame, Glows::kInAir);
    graphics_.reset_target();
    graphics_.set_settings(before);
    return canvas_;
}

// Whether anything in the picture shows what stands on it: water, puddles or a polished floor.
bool Scene::has_mirrors(const Lighting& lighting) const {
    bool found = lighting.rain() || lighting.is_wet();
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
            bodies_.enter(rooms_.floor(), contents.lighting.snows(), contents.lighting.needs_lamps(), contents.time, contents.lighting.season(), rooms_.level().has_pumpkins());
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
void Scene::draw_back(const Frame& frame, const Contents& contents) {
    const bool sky = contents.sky;
    const Rectangle all{0, 0, static_cast<float>(camera.width()), static_cast<float>(camera.height())};
    if (const RoomModel* const here = rooms_.current(); camera.is_around() && here && here->relief.closed && !sky) {
        if (!shaders_.has(ShaderSet::kDarkness)) {
            const Colour dark = dark_around(frame, *here);
            const auto byte = [](float part) { return static_cast<uint32_t>(std::lrint(255 * std::clamp(part, 0.0f, 1.0f))); };
            graphics_.clear(0xff000000u | byte(dark.blue) << 16 | byte(dark.green) << 8 | byte(dark.red));
            return;
        }
        look_at_all();
        graphics_.set_blending(false);
        graphics_.set_shader(shaders_[ShaderSet::kDarkness]);
        put_dark(frame, *here);
        put_picture(graphics_, graphics_.plain().texture, all);
        graphics_.set_blending(true);
        graphics_.set_shader(-1);
        return;
    }
    look_at_all();
    graphics_.set_blending(false);
    graphics_.set_shader(shaders_[ShaderSet::kBack]);
    Look(graphics_, shaders_, frame).put_back();
    put_picture(graphics_, graphics_.plain().texture, all, 16);
    graphics_.set_blending(true);
    if (!sky && !camera.is_around() && distant_view_.draw(frame) && shaders_.has(ShaderSet::kRooms)) {
        draw_dark();
        mark_rooms(frame);
    }
    look_at_all();
    const float pace = 0.05f * static_cast<float>(passed_);
    stars_ = std::clamp(sky ? 1.0f : 0.0f, stars_ - pace, stars_ + pace);
    if (sky && stars_ > 0 && !shaders_.has(ShaderSet::kStars) && distant_view_.draw(frame, stars_)) look_at_all();  // a few clouds between those stars
    if (stars_ > 0 && shaders_.has(ShaderSet::kStars)) {
        graphics_.set_blend_factors(2, 1, 1, 2);
        graphics_.set_shader(shaders_[ShaderSet::kStars]);
        put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
        const CloudBanks* banks = contents.horizon ? &contents.horizon->clouds() : nullptr;
        const int texture = banks ? banks->texture() : 0;
        put_texture(graphics_, "Banks", texture ? texture : shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
        put(graphics_, "Cover", texture ? banks->strength() : 0.0f);
        put(graphics_, "RoofScreen", {1.0f / static_cast<float>(size_.width), 1.0f / static_cast<float>(size_.height)});
        if (const auto* room = rooms_.current()) {
            const bool boss = room->index == 1;
            auto& roof = boss ? crown_ : last_roof_;
            if (!roof || !roof->fits(room->place)) roof = std::make_unique<LastRoof>(camera, boss);
            roof->place(room->place);
            roof->draw(graphics_, frame, all, stars_, quality_);
        }
    }
    graphics_.set_shader(-1);
}

// What is around a closed room and over its walls: a dark that has the colour of its shade, and far away some of its haze (kDarkAround)
void Scene::put_dark(const Frame& frame, const RoomModel& room) {
    constexpr float kLit = 0.20f;
    const Mood& mood = frame.lighting.mood();
    const Colour dark = dark_around(frame, room), lit = (mood.back + mood.haze) * (kLit * left_around(frame, room));
    put(graphics_, "Vault", {dark.red, dark.green, dark.blue, room.relief.closed ? static_cast<float>(ClosedWalls::kNight) : 0.0f});
    const NearWalls walls(camera, around_x, around_y);
    put(graphics_, "Sinks", {walls.across, walls.down, walls.off, walls.low});
    put(graphics_, "InTheDark", {lit.red, lit.green, lit.blue, static_cast<float>(0.5 - camera.cosine() / camera.sine() * camera.focal() / camera.height())});
}

// Whether a wall of his room stands between that eye and the middle of what is at a place.
bool Scene::is_behind_wall(double x, double y) const {
    constexpr double kMiddle = 8;
    if (!camera.is_around()) return false;
    if (thinning_.has_house_before(rooms_, camera, x, y, rooms_.floor_at(x, y))) return true;
    return NearWalls(camera, around_x, around_y).hide(camera.eye(), camera.leaning(), x, y, rooms_.floor_at(x, y) + kMiddle, [&](double at_x, double at_y) { return NearWalls::stone_at(rooms_, at_x, at_y); });
}

// For an eye that goes around the player: what hides something in any order, as the canvas knows how far away everything is, and then what shines, drifts
// and falls before that.
void Scene::draw_around(const Frame& frame, const Contents& contents) {
    graphics_.clear_depth();
    const bool is_outside = contents.horizon && !contents.sky && Horizon::is_there(rooms_);
    if (is_outside) graphics_.clear(0);
    else draw_back(frame, contents);
    air_.begin(frame, contents.flying ? *contents.flying : contents.effects.particles(), contents.effects.shown(), contents.effects.pieces(), &water);
    if (!has_cut_) thinning_.clear();
    before_him_.clear();
    hung_.gather(before_him_);
    doors_.gather(before_him_);
    thinning_.update(rooms_, bodies_, contents.stands, before_him_, camera, around_x, around_y, around_z, passed_, !has_cut_);
    thinning_.dodging.update(walk);
    broken_.begin(frame, contents.early);
    standing_.begin(frame, {&structure_, &shadows_, light_map_.canvas(), nullptr, &thinning_});
    put_cut(&contents);
    const RoomModels::Watched watched(rooms_, camera);
    graphics_.set_depth(Graphics::kTested | Graphics::kHiding);
    standing_.draw_bodies(frame);
    water.draw_lava(frame);
    drape(frame, contents.sky ? Relief::kUpperRim : Relief::kLowerRim, rooms_.count() == 1 ? Relief::kWays : Relief::kRoof);
    if (is_outside) {
        // Only where the ground does not hide it. What stands on that can have soft edges and comes later.
        look_at_all();
        contents.horizon->draw(frame, rooms_);
    }
    standing_.draw_storeys(frame);
    {
        // Walls that look away from it are not there (drape_room).
        const InDepth lies(graphics_, kLyingOn | Graphics::kOneSided);
        for (const bool upper : {false, true}) soot_.draw(frame, upper);
    }
    {
        const InDepth lies(graphics_, kLyingOn);
        look_at_room();
        for (const bool upper : {false, true}) fairy_pool_.draw(frame, {shadows_, shades_, mirror_, water, light_map_, size_, &thinning_}, upper);
        rills_.draw(frame);
        windows_.draw(frame);
        // One looks through the storey's wall there. So its glass hides what comes later behind that, like the way that begins behind a door (DoorDrawing).
        const InDepth fixed(graphics_, kFixedTo);
        tall_windows_.draw(frame);
    }
    standing_.draw_solid(frame);
    standing_.draw_shades(frame);
    {
        const InDepth lies(graphics_, kLyingOn);
        // Water has soft edges, so it leaves no depths before all of it is there. What stands behind it lies there already.
        for (const Falls::Part part : {Falls::kStanding, Falls::kAtUpper, Falls::kOverEdge}) draw_falls(frame, part);
        falls_.leave_depths(frame);
        graphics_.set_filter(false);
        glows_.draw(frame, Glows::kOnLowerFloor);
        glows_.draw(frame, Glows::kOnUpperFloor);
        frame.lighting.screens.draw(graphics_, shaders_, camera, kLowerFloor);
        frame.lighting.screens.draw(graphics_, shaders_, camera, 0);
        frame.lighting.spots.draw_on_floor(graphics_, shaders_, camera);
        draw_mist(frame);
    }
    {
        const InDepth drifts(graphics_, kSeenThrough);
        ground_fog_.draw_around(frame);
    }
    standing_.draw_thin(frame);
    if (has_thin_above_) {
        draw_as_one(graphics_, false, [&] { drape(frame, Relief::kUpper, Relief::kUpper, true); });
    }
    const InDepth seen_through(graphics_, kSeenThrough);
    sunbeams_.draw(frame);
    shafts_.draw(frame, water);
    frame.lighting.spots.draw_in_air(graphics_, shaders_, frame.camera, frame.time);
    glows_.draw(frame, Glows::kInAir);
    standing_.draw_soft(frame);
    draw_fireworks(frame, false);
    rain_.draw(frame, contents.rain ? *contents.rain : contents.effects.storm().rain());
    if (contents.lighting.snows()) snowfall_.draw(frame);
    graphics_.set_depth(0);
}

// What the shaders of the scene need for that (ShaderSet): a pixel of something is there or not, what lies before an eye in a cliff opens, and the wall where
// there is a way through it. The walls around him lean back as far as the eye has climbed them. Nothing of it for any other eye.
void Scene::put_cut(const Contents* contents) {
    constexpr double kChest = 13, kHead = 16, kClear = 10, kClearOutside = 3, kClearOfWay = -12, kHangs = 10, kEye = 6;
    const bool in_wall = contents && opens > 0.02;
    float opened = 0, of_wall = 0, before_heads = 0, before_bodies = 0, before_way = 0, beyond[3] = {0, 0, 1}, between[3] = {0, 0, 0}, far_at[2] = {0, 1}, floor_at = 0;
    float hole_at[3][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, hole_size[3] = {0, 0, 0};
    if (contents) between[2] = static_cast<float>(camera.eye().z);
    if (contents && !contents->heroes.empty()) {
        const double link_x = around_x, link_y = around_y, floor = around_z;
        floor_at = static_cast<float>(floor);
        if (in_wall) {
            // From the eye on until right before him. The head of whoever stands upright is nearer to an eye that looks down.
            const auto until = [&](double far, double much = 1) { return static_cast<float>(TiltedCamera::depth_at(kEye + (std::max(far, kEye) - kEye) * std::min(opens * much, 1.0))); };
            const double chest = camera.far_of(link_x, link_y, floor + kChest);
            // Under the open sky the boulders of a cliff are right behind him.
            opened = until(chest - (rooms_.current() && rooms_.is_open_to_sky(rooms_.current()->place) ? kClearOutside : kClear));
            of_wall = before_bodies = before_way = opened;
            before_heads = until(camera.far_of(link_x, link_y, floor + kChest + kHead) - kClear);
            // Out of a wall into a room: of that everything stays, and he may go aside right behind the end of the way.
            if (passage.leads != 0) {
                (passage.across ? beyond[0] : beyond[1]) = static_cast<float>(passage.leads), beyond[2] = static_cast<float>(passage.leads * passage.exit + 1);
                const Leaning& walls = camera.leaning();
                const double from = passage.across ? walls.north : walls.west, to = passage.across ? walls.south : walls.east;
                between[0] = static_cast<float>((from + to) / 2), between[1] = static_cast<float>((to - from) / 2 - kHangs);
                const double wall = camera.far_of(passage.across ? passage.exit : passage.x, passage.across ? passage.y : passage.exit, floor + kChest) + kHangs;
                before_bodies = std::min(before_bodies, until(wall)), before_heads = std::min(before_heads, until(wall));
                // The wall itself goes with the way that leads through it, down to its foot, which stands out into the room. Only its own side is open (Beyond).
                of_wall = before_way = until(chest - kClearOfWay, 2);
            }
        }
        const TiltedCamera::Depths depths = TiltedCamera::depths();
        std::copy(std::begin(depths.at), std::end(depths.at), far_at);
        if (DoorDrawing::Hole hole; doors_.has_hole(hole) && hole.much > 0.01f) {
            // It opens from its middle to both sides.
            const float part = hole.much * hole.much * (3 - 2 * hole.much);
            float &first = hole.across ? hole.place.top : hole.place.left, &last = hole.across ? hole.place.bottom : hole.place.right;
            const float middle = (first + last) / 2, half = (last - first) / 2 * part;
            first = middle - half, last = middle + half;
            const TiltedCamera::Places places = camera.places(size_.width, size_.height);
            const double from[] = {static_cast<double>(hole.place.left), static_cast<double>(hole.place.top), hole.low};
            for (int way = 0; way < 3; way++) {
                for (int i = 0; i < 4; i++) hole_at[way][i] = static_cast<float>(places.at[way][i] - (i ? 0 : from[way]));
            }
            hole_size[0] = hole.place.right - hole.place.left, hole_size[1] = hole.place.bottom - hole.place.top, hole_size[2] = static_cast<float>(hole.high);
        }
    }
    const Leaning& walls = camera.leaning();
    for (int number = 0; number < ShaderSet::kKinds; number++) {
        const ShaderSet::Kind kind = static_cast<ShaderSet::Kind>(number);
        if (!ShaderSet::leans(kind) || !shaders_.has(kind)) continue;
        const bool is_figure = kind == ShaderSet::kCard || kind == ShaderSet::kFigure || kind == ShaderSet::kGameFigure, burns = kind == ShaderSet::kFlame || kind == ShaderSet::kTorch || kind == ShaderSet::kEmber;
        const bool is_solid = kind != ShaderSet::kFall && kind != ShaderSet::kRill && kind != ShaderSet::kWindow && kind != ShaderSet::kTallWindow && kind != ShaderSet::kWay;
        const bool is_meadow = kind == ShaderSet::kMeadow || kind == ShaderSet::kAroundMeadow;
        const bool is_floor_only = kind == ShaderSet::kPaintedThing || kind == ShaderSet::kEmber;
        graphics_.set_shader(shaders_[kind]);
        put(graphics_, "WallsAt", {static_cast<float>(walls.west), static_cast<float>(walls.north), static_cast<float>(walls.east), static_cast<float>(walls.south)});
        if (contents && !is_floor_only) {
            put(graphics_, "LeanLow", {static_cast<float>(walls.sides[0]), static_cast<float>(walls.sides[1]), static_cast<float>(walls.sides[2]), static_cast<float>(walls.sides[3])});
            put(graphics_, "LeanHigh", {static_cast<float>(walls.above[0]), static_cast<float>(walls.above[1]), static_cast<float>(walls.above[2]), static_cast<float>(walls.above[3])});
        } else {
            put(graphics_, "LeanLow", {0, 0, 0, 0});
            put(graphics_, "LeanHigh", {0, 0, 0, 0});
        }
        put(graphics_, "LeanZ", {static_cast<float>(walls.foot), static_cast<float>(walls.high())});
        if (!ShaderSet::is_in_depth(kind)) continue;
        put(graphics_, "CutAt", !contents || burns || kind == ShaderSet::kDrain ? 0.0f : is_solid ? kOfSolid : kOfSoft);
        put(graphics_, "Thin", 0.0f);
        put(graphics_, "Flames", contents && !contents->heroes.empty() && burns ? 1.0f : 0.0f);
        if (kind == ShaderSet::kBody || kind == ShaderSet::kPlant || kind == ShaderSet::kAroundPlant) put(graphics_, "Soft", contents ? 1.0f : 0.0f);
        if (kind == ShaderSet::kBody) put(graphics_, "Sides", contents ? 1.0f : 0.0f);
        if (kind == ShaderSet::kRelief && is_full(quality_)) {
            constexpr float kWider = 2;  // pixels: what touches the floor darkens some of it around itself
            float places[4 * Thinning::kFaint] = {}, faint[Thinning::kFaint] = {};
            for (int i = 0; i < Thinning::kFaint; i++) {
                const Thinning::Faint& one = thinning_.faint()[i];
                const float place[] = {one.x, one.y, 1 / (one.wide + kWider), 1 / (one.deep + kWider)};
                std::copy(std::begin(place), std::end(place), places + 4 * i);
                faint[i] = contents ? one.much : 0;
            }
            put(graphics_, "FaintAt", places);
            put(graphics_, "Faint", faint);
        }
        const bool is_relief = kind == ShaderSet::kRelief || kind == ShaderSet::kReliefFloorDry || kind == ShaderSet::kReliefWallDry || kind == ShaderSet::kReliefWall;
        if (is_relief) put(graphics_, "Viewer", {static_cast<float>(camera.eye().x), static_cast<float>(camera.eye().y), static_cast<float>(camera.eye().z), contents ? 1.0f : 0.0f});
        put(graphics_, "Opens", {is_meadow ? 0 : is_relief || kind == ShaderSet::kSoot ? of_wall : kind == ShaderSet::kWay ? before_way : is_figure ? before_heads : before_bodies, floor_at});
        put(graphics_, "Beyond", beyond);
        put(graphics_, "Within", between);
        put(graphics_, "FarAt", far_at);
        // Whoever is in there stays, and the way that one sees then.
        if (is_figure || is_meadow || kind == ShaderSet::kWay) put(graphics_, "Hole", {0, 0, 0});
        else put(graphics_, "Hole", hole_size);
        put(graphics_, "HoleX", hole_at[0]);
        put(graphics_, "HoleY", hole_at[1]);
        put(graphics_, "HoleZ", hole_at[2]);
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
    soot_.draw(frame, false);
    fairy_pool_.draw(frame, {shadows_, shades_, mirror_, water, light_map_, size_}, false);
    if (contents.on_lower.draw) contents.on_lower.draw(contents.on_lower.self);
    standing_.draw_on_faces(frame, structure_, false);
    glows_.draw(frame, Glows::kOnLowerFloor);
    frame.lighting.screens.draw(graphics_, shaders_, camera, kLowerFloor);
    standing_.draw(frame, kLevelLower, RoomModels::kPlain, {Props::kOnLower, Props::kOnLower});
    standing_.draw(frame, kLevelAboveLower, RoomModels::kPlain, kNothing);

    drape(frame, Relief::kUpperRim, Relief::kUpper);
    soot_.draw(frame, true);
    if (contents.grove) contents.grove->draw_ground(frame);
    look_at_room();
    fairy_pool_.draw(frame, {shadows_, shades_, mirror_, water, light_map_, size_}, true);
    rills_.draw(frame);
    windows_.draw(frame);
    standing_.draw_on_faces(frame, structure_, true);
    glows_.draw(frame, Glows::kOnUpperFloor);
    frame.lighting.screens.draw(graphics_, shaders_, camera, 0);
    frame.lighting.spots.draw_on_floor(graphics_, shaders_, camera);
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
    standing_.draw_over_ways(frame);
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
    falls_.draw_springs(frame);
    tall_windows_.draw(frame);
    standing_.draw_on_walls(frame);
    shafts_.draw(frame, water);
    frame.lighting.spots.draw_in_air(graphics_, shaders_, frame.camera, frame.time);
}

// --- Relief ----------------------------------------------------------------------------------------------------------

// Whether that eye is before one face of a closed wall. Those over which it has gone lean back until it is (leaning.h).
bool Scene::is_before(const Relief::Part& part) const {
    constexpr double kLean = 6;  // pixels. So far behind their foot they stand high up
    const double line = static_cast<double>(part.line), way = part.across + part.down;
    const Leaning& leaning = camera.leaning();
    if ((static_cast<double>(part.down ? camera.eye().y : camera.eye().x) - line) * way > -kLean) return true;
    const int side = part.down > 0 ? Leaning::kNorth : part.down < 0 ? Leaning::kSouth : part.across > 0 ? Leaning::kWest : Leaning::kEast;
    if (leaning.sides[side] <= 0 && leaning.above[side] <= 0) return false;
    const double behind = (leaning.face(side) - line) * way;
    return behind > -Leaning::kBefore && behind < Leaning::kEnds;
}

double Scene::above_gone(const RoomModel& room) const {
    if (!camera.is_around() || !room.relief.closed) return 0;
    const double crown = room.relief.walls ? room.relief.walls->base() + room.relief.walls->high() : static_cast<double>(kWallHeight);
    const double high = std::clamp((static_cast<double>(camera.eye().z) - (crown + 8)) / 14.0, 0.0, 1.0);
    // camera.cosine() is sin(down): keep storeys as today for a low eye (~12 deg), fade softly as the eye looks down over the crown (20..30 deg).
    const double down = std::clamp((camera.cosine() - 0.342) / (0.500 - 0.342), 0.0, 1.0);
    const double part = high * down;
    return part * part * (3 - 2 * part);
}

// Lays the flat pictures over the rooms, from one pass to another.
void Scene::drape(const Frame& frame, Relief::Pass first, Relief::Pass last, bool thin_above) {
    if (!thin_above) has_thin_above_ = false;
    const double top = camera.north() - kAbove, bottom = camera.south() + kBelow;
    const Look look(graphics_, shaders_, frame);
    constexpr ShaderSet::Kind kVariants[] = {ShaderSet::kRelief, ShaderSet::kReliefFloorDry, ShaderSet::kReliefWallDry, ShaderSet::kReliefWall};
    struct Bound {
        bool drape = false;
        int pass = -1;
        const RoomModel* room = nullptr;
        bool is_foot = false, was_near = false;
        float lit = 1, gone = 0;
    } states[std::size(kVariants)];
    bool begun = false;
    int active = -1;
    // Where all light and shade of a floor is, and how high it lies
    const auto put_floor = [&](bool is_upper) {
        look.put_lamps(is_upper ? Lamps::kUpper : Lamps::kLower);
        put(graphics_, "OnFloor", shadows_.mapping(atlas, is_upper).numbers);
        put(graphics_, "Screen", {1 / static_cast<float>(size_.width), 1 / static_cast<float>(size_.height), is_upper ? 1.0f : 0.0f, is_upper ? 0 : kLowerFloor});
        put(graphics_, "Floor", is_upper ? 0 : kLowerFloor);
        if (!is_full(quality_)) light_map_.put_walls(shadows_, is_upper);
    };
    const auto bind_variant = [&](int slot, int number, Atlas::Place place, bool upper) {
        if (!begun) look_at_room(), begun = true;
        Bound& b = states[slot];
        const bool switched = active != slot;
        if (switched) {
            graphics_.set_shader(shaders_[kVariants[slot]]);
            active = slot;
            // Texture stages are shared across shaders while each shader assigns its own stage numbers.
            look.put_patterns();
            put_texture(graphics_, "Shadow", shadows_.canvas(), Graphics::kFiltered);
            shadows_.put_prints(frame);
            put_texture(graphics_, "Light", light_map_.canvas(), Graphics::kFiltered);
            put_texture(graphics_, "Mirror", mirror_.canvas(), Graphics::kFiltered);
            put_texture(graphics_, "Water", water.canvas(), Graphics::kFiltered);
            structure_.put(atlas, place);
        }
        if (!b.drape) {
            look.put_matter();
            look.put_wind();
            b.drape = true;
        }
        if (b.pass != number) {
            look.put_flat(place, frame.density);
            if (!switched) structure_.put(atlas, place);
            put(graphics_, "OnWater", water.mapping(upper ? Water::kOnUpper : Water::kOnLower).numbers);
            water.put_waves(upper);
            put(graphics_, "Castle", frame.stage.castle > 0 ? static_cast<float>(std::max(1 - 2 * camera.low(), 0.0)) : 0.0f);
            put_floor(upper);
            b.pass = number;
            b.room = nullptr;
            b.is_foot = b.was_near = false;
            b.lit = 1;
            b.gone = 0;
        }
        return switched;
    };
    // The rims of all rooms come first: during a room change each lies under the other room.
    for (int number = first; number <= last; number++) {
        const Relief::Pass pass = static_cast<Relief::Pass>(number);
        if (!rooms_.has_part(pass, top, bottom)) continue;
        const Atlas::Place place = place_of(pass);
        const bool upper = place != Atlas::kLower;
        const RoomModel *raised = nullptr, *faces_room = nullptr;
        int faces_slot = -1;
        Relief::Part faces{};  // of closed walls, as many as lie beside each other. They are drawn at once.
        const auto draw_faces = [&] {
            if (faces.count > 0) graphics_.draw_mesh(faces_room->relief_mesh, faces.first, faces.count, flat_);
            faces.count = 0;
            faces_room = nullptr;
            faces_slot = -1;
        };
        const auto slot_of = [&](const RoomModel& room, const Relief::Part& part, bool is_near) -> int {
            if (quality_ != Quality::kSmallest) return 0;
            const Lighting::Room& light = frame.lighting.room(room.index);
            const bool is_level = part.layer == Relief::kLevel;
            const bool has_water = is_near && liquid_on(room, pass).on > 0.0f && part.has_water_face;
            const bool has_lava = room.lava.right > room.lava.left;
            const bool has_rain = is_level && (light.rain || light.soaked > 0.0f);
            if (is_level && !part.has_plain) return has_water || has_lava || has_rain || part.has_blades || shaders_.for_title() ? 0 : 1;
            return has_water || has_lava || part.has_blades ? 3 : 2;
        };
        rooms_.each_part(pass, top, bottom, [&](const RoomModel& room, const Relief::Part& part) {
            const float way = pass == Relief::kWays ? room.ways[part.side] : 1;
            const bool is_face = part.across || part.down;
            if (part.cap && (thin_above || above_gone(room) <= 0.001)) return;
            if (thin_above != part.above) {
                if (part.above) {
                    const double gone = above_gone(room);
                    if (gone > 0.001) {
                        if (gone < 0.999) has_thin_above_ = true;
                        return;
                    }
                } else {
                    return;
                }
            }
            const double fade = thin_above ? above_gone(room) : 0;
            if (thin_above && (fade <= 0.001 || fade >= 0.999)) return;
            if (way <= 0 || (pass == Relief::kWays && room.is_buried(part.side)) || (is_face && camera.is_around() && !is_before(part))) return;
            // Walls lean a little beyond their rows.
            constexpr float kLeans = 2 * kTile;
            const bool is_near = water.reaches(upper, part.top - kLeans, part.bottom + kLeans);
            const int slot = slot_of(room, part, is_near);
            if (!thin_above && is_face && &room == faces_room && slot == faces_slot && faces.count > 0 && part.first == faces.first + faces.count &&
                part.has_trodden == faces.has_trodden && part.has_bricks == faces.has_bricks && part.has_hewn == faces.has_hewn) {
                faces.count += part.count;
                return;
            }
            draw_faces();
            if (camera.is_around() && pass != Relief::kWays && !thinning_.shows(room, static_cast<double>(part.top), static_cast<double>(part.bottom))) return;
            const bool switched = bind_variant(slot, number, place, upper);
            Bound& b = states[slot];
            // Ways lie in the dark before they are gone. What lies over the edge of a room lets that be seen.
            const bool is_over = pass == Relief::kWays && part.side == Relief::kOverEdge;
            const float light = is_over ? 1 : way;
            const bool is_other = &room != b.room, turns = b.is_foot != (part.layer == Relief::kFoot);
            if (is_other) drape_room(frame, room, pass), b.lit = 1;
            else if (graphics_.depth()) graphics_.set_depth(room.relief.closed ? graphics_.depth() | Graphics::kOneSided : graphics_.depth() & ~Graphics::kOneSided);
            if (is_other || is_near != b.was_near) put_wet(frame, room, pass, b.was_near = is_near);
            if (light != b.lit) look.put_room(frame.lighting.room(room.index), room.present * light);
            if (const float goes = thin_above ? static_cast<float>(fade) : is_over ? 1 - way : 0; goes != b.gone) put(graphics_, "Gone", b.gone = goes);
            if (turns) b.is_foot = !b.is_foot, put_floor(upper && !b.is_foot);
            else if (switched && !is_full(quality_)) light_map_.put_walls(shadows_, upper && !b.is_foot);
            if (switched || is_other || turns) shades_.put(room, upper && !b.is_foot);
            b.room = &room;
            b.lit = light;
            put(graphics_, "Level", part.layer == Relief::kLevel ? std::max(room.relief.goes_on, 1.0f) : 0.0f);
            put(graphics_, "HasTrodden", part.has_trodden ? 1.0f : 0.0f);
            put(graphics_, "StoneKind", {part.has_bricks ? 1.0f : 0.0f, part.has_hewn ? 1.0f : 0.0f});
            if (is_face) {
                faces = part;
                faces_room = &room;
                faces_slot = slot;
                return;
            }
            // The walls around that eye lean, and Thinning has left out what it does not see.
            if (camera.is_around()) {
                const GroundCast* const cast = room.ground[upper].cast.get();
                const bool is_ground = part.layer == Relief::kLevel && pass <= Relief::kUpper && cast;
                // What has a body lies over the plane that shows its picture, so it comes first and hides that.
                if (is_ground && std::exchange(raised, &room) != &room) {
                    constexpr ClosePicture::Matter kMatters[] = {ClosePicture::kSoil, ClosePicture::kSand, ClosePicture::kStone};
                    for (const GroundCast::Layer layer : {GroundCast::kEarth, GroundCast::kSandy, GroundCast::kStony}) {
                        if (layer == GroundCast::kSandy && !cast->has_sand) continue;
                        look.put_close(room.snows && layer != GroundCast::kStony ? ClosePicture::kSnow : kMatters[layer], room.snows);
                        near_ground_.draw(*cast, camera, layer, flat_);
                    }
                    look.put_close();
                }
                return graphics_.draw_mesh(room.relief_mesh, part.first, part.count, flat_);
            }
            constexpr int kWorth = 256;  // quads for one more call
            const int begin = static_cast<int>(part.first), end = begin + static_cast<int>(part.count);
            room.ground_and_walls.each_shown(camera, begin, end, kWorth, [&](int from, int to) {
                graphics_.draw_mesh(room.relief_mesh, static_cast<uint32_t>(from), static_cast<uint32_t>(to - from), flat_);
            });
        });
        draw_faces();
        for (size_t i = 0; i < std::size(kVariants); i++) {
            if (states[i].gone > 0) {
                if (active != static_cast<int>(i)) graphics_.set_shader(shaders_[kVariants[i]]), active = static_cast<int>(i);
                put(graphics_, "Gone", states[i].gone = 0);
            }
        }
    }
    if (!begun) return;
    graphics_.set_depth(graphics_.depth() & ~Graphics::kOneSided);
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

// What lies on the floor that a pass draws. None does on what rises above it.
const LiquidLook& Scene::liquid_on(const RoomModel& room, Relief::Pass pass) const {
    return pass <= Relief::kUpper ? water.look_in(room, pass > Relief::kLower) : look_of(Liquid::kNone, room.floor, room.place.is_outdoors);
}

// Only ground near a liquid asks how far its shore is. The castle's moat is a few rows of all the forest, and pools are a corner of their room.
void Scene::put_wet(const Frame& frame, const RoomModel& room, Relief::Pass pass, bool is_near) {
    const Lighting::Room& light = frame.lighting.room(room.index);
    put(graphics_, "Wet", {is_near ? liquid_on(room, pass).on : 0.0f, light.mood.polish, frame.time, light.open});
}

// What the shader of the relief has to know of a room.
void Scene::drape_room(const Frame& frame, const RoomModel& room, Relief::Pass pass) {
    const Look look(graphics_, shaders_, frame);
    const Lighting::Room& light = frame.lighting.room(room.index);
    const LiquidLook& liquid = liquid_on(room, pass);
    const Roofs::Place roof = roofs.place_of(room);
    look.put_room(light, room.present);
    if (is_full(quality_)) {
        const PassingShade& over = frame.lighting.passing_shade;
        const float strength = frame.lighting.moment().where() == room.index ? over.strength : 0;
        put(graphics_, "Swimming", {over.x, over.y, strength, over.length / 2});
    }
    look.put_ways(room);
    // From outside one sees the round tower here instead of the unfinished back of the way into the room.
    const bool outside = frame.floor == 13 && room.index == 0;
    put(graphics_, "Parapet", outside ? static_cast<float>(room.place.bottom()-76) : 0.0f);
    look.put_passage(room.passage);
    put(graphics_, "Fall", {light.main.fall.across, light.main.fall.down});
    // The turf on the cliffs around the village is dark, so that nobody looks there. Who stands before them sees it go on into the land.
    const bool goes_on = room.around && roof.x < 0 && roof.y == 1;
    put(graphics_, "Roof", {roof.x, goes_on ? 0.30f : roof.y});
    if (camera.is_around()) {
        put_dark(frame, room);
        const uint32_t stone = wall_colour(std::max(room.relief.wall_kind, 0), 3);
        const float open = light.open / 255;
        put(graphics_, "Afar", {static_cast<float>(stone >> 16) * open, static_cast<float>(stone >> 8 & 255) * open, static_cast<float>(stone & 255) * open});
    }
    if (graphics_.depth()) graphics_.set_depth(room.relief.closed ? graphics_.depth() | Graphics::kOneSided : graphics_.depth() & ~Graphics::kOneSided);
    const WallGrowth growth = wall_growth(room.relief.wall_kind);
    put(graphics_, "Growth", {growth.red, growth.green, growth.blue, growth.much});
    put(graphics_, "Laid", growth.low ? 1.0f : 0.0f);
    put(graphics_, "Rough", wall_roughness(room.relief.wall_kind));
    // Only the swell reaches beyond the shelf, and only onto this relief. The light never enters the list of lamps.
    const auto& seams = room.storey.seams;
    const auto send = [&](const char* name, size_t i) {
        if (!room.hall || i >= seams.size()) return put(graphics_, name, {0, 0, 0, 0});
        const auto beat = frame.lighting.glow().beat(room.hall->glow);
        const float swell = beat.at(seams[i].x, seams[i].y) - beat.rest;
        put(graphics_, name, {static_cast<float>(seams[i].x), static_cast<float>(seams[i].y), static_cast<float>(room.storey.crown), swell * room.above});
    };
    send("Reflected", 0);
    send("ReflectedOther", 1);
    put(graphics_, "Swept", wall_swept(room.relief.wall_kind));
    const StoneVariety variety = stone_variety(room.relief.wall_kind);
    put(graphics_, "OneHue", {variety.one[0], variety.one[1], variety.one[2]});
    put(graphics_, "OtherHue", {variety.other[0], variety.other[1], variety.other[2], variety.loose});
    put(graphics_, "WholeHue", {variety.whole[0] - 1, variety.whole[1] - 1, variety.whole[2] - 1});
    put(graphics_, "TimberHue", {variety.timber[0] - 1, variety.timber[1] - 1, variety.timber[2] - 1});
    put(graphics_, "Housed", is_house_kind(room.relief.wall_kind) ? 1.0f : 0.0f);
    put(graphics_, "Crag", is_crag(room.relief.wall_kind) ? (room.place.is_outdoors ? kSunnyRock : 1.0f) : 0.0f);
    look.put_polish(room, pass > Relief::kLower);
    const Colour evening = water_at_hour(frame.lighting, room);
    put(graphics_, "Deep", {liquid.deep[0], liquid.deep[1], liquid.deep[2], liquid.deep[3] * evening.green});
    put(graphics_, "Shallow", {liquid.shallow[0] * evening.red, liquid.shallow[1] * evening.green, liquid.shallow[2] * evening.blue, liquid.shallow[3]});
    put(graphics_, "Web", liquid.web);
    put(graphics_, "Stream", liquid.stream);
    put(graphics_, "Takes", liquid.takes);
    put(graphics_, "Ground", liquid.ground);
    // Without the sun the net on its bed is faint. The best qualities find out by themselves how much light falls straight on it.
    const float net = !is_full(quality_) && room.evening ? 0.7f : 1.0f;
    put(graphics_, "Lit", {liquid.lit[0] * net, liquid.lit[1], liquid.lit[2], liquid.lit[3]});
    put_sky(graphics_, frame.lighting, room);
    put(graphics_, "Ice", room.snows ? 1.0f : 0.0f);
    const bool has_lava = room.lava.right > room.lava.left;
    const Water::Place floor = place_of(pass) == Atlas::kLower ? Water::kOnLower : Water::kOnUpper;
    put(graphics_, "Lava", has_lava ? water.mapping(Water::kLava).numbers[0] - water.mapping(floor).numbers[0] : 0.0f);
    if (!is_full(quality_)) return;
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
    if (camera.is_around()) Afloat::put(graphics_, 1500);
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
        const bool is_around = camera.is_around();
        const double left = all.left, right = all.right, west = (is_around ? camera.west() : camera.x) - kAround, east = (is_around ? camera.east() : camera.x + camera.width()) + kAround;
        if (room.floor > 0 || room.land.left <= 0) return draw(std::max(left, west), std::min(right, east), {from});
        // Beside the first floor there is none on the castle's wall.
        const double middle = (room.left + room.right) / 2;
        const auto beside = [&](double edge, double inwards) { return RainDrawing::Begin{room.top > KeptFloor::kTop ? kEverywhere : Valley::wall_line(edge), edge, inwards}; };
        draw(std::min(camera.west(), west), middle, beside(left, 1));
        draw(middle, std::max(camera.east(), east), beside(right, -1));
    });
}

}  // namespace beyond
