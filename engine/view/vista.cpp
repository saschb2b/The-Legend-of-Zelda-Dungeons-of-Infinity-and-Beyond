#include "view/vista.h"

#include <algorithm>
#include <cmath>

#include "core/stopwatch.h"
#include "view/laying.h"
#include "view/read.h"
#include "view/shader_tools.h"
#include "view/valley.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180;
// From where the plants are seen: about as the camera does while the title waits.
constexpr PlantSight kSight{0.2868, 0.9580};

}  // namespace

Vista::Vista(World& world, Drawing& drawing, Picture& picture, ShaderSet& shaders, QualityChoice& choice)
    : drawing_(drawing), graphics_(drawing.graphics), picture_(picture), shaders_(shaders), choice_(choice), kept_(world, drawing),
      rooms_(world, drawing.graphics, &kept_), games_(world.game), things_(world, rooms_, games_), lighting_(world, rooms_), staging_(world, rooms_), effects_(world, drawing, rooms_, lighting_),
      heights_(drawing, shaders, find_sprite(world.game, "sNovaPlace_Far")), grove_(drawing.graphics, shaders), scene_(drawing.graphics, shaders, rooms_), lens_(drawing.graphics, shaders) {}

Vista::~Vista() { close(); }

Size Vista::canvas_for(const Size& window, Quality quality, int steps, int most) {
    constexpr double kFiner = 1.5, kFinest = 2160;  // as in fitting.cpp
    double part = std::min(steps / (is_full(quality) ? most : unit_of(window)), 1.0);
    if (quality == Quality::kBest && window.height * part * kFiner <= kFinest) part *= kFiner;
    const auto pixels = [&](int side) { return std::max(static_cast<int>(std::lround(side * part)), 1); };
    return {pixels(window.width), pixels(window.height)};
}

bool Vista::open(const Size& window, const Size& rooms, int own, bool unseen) {
    const bool is_lost = canvas_ && !has_picture();  // with the context. Nobody sees anything until all of it is back
    if (is_lost) is_ready_ = false;
    const bool may_change = unseen || is_lost || is_unsettled_ || !is_open_ || window != window_ || own != own_, are_slow = shaders_.are_slow(), was_open = is_open_;
    waits_ = waits_ || !was_open;
    most_ = steps_in(rooms);
    choice_.be_careful(are_slow);
    if (may_change) choice_.begin(most_, own);
    ask_for_shaders(choice_.best(), own > 0);
    if (!may_change) return true;
    // A test does not wait for anything. Everybody else keeps what there is until a picture can be drawn with the other.
    if (!choice_.on() || shaders_.ready(choice_.best())) {
        own_ = own;
        fit(window, choice_.best());
    } else if (is_open_ && window != window_) {
        fit(window, quality_);
    }
    if (!is_open_) return false;
    // As much as fits into the time between two pictures
    constexpr double kLongest = 0.005;
    const double begun = Stopwatch::now();
    while (!is_ready_ && (!choice_.on() || is_lost || Stopwatch::now() - begun < kLongest)) prepare();
    if (is_ready_ && choice_.unknown()) measure();
    else if (is_ready_ && was_open && unseen && !canvas_) draw_scene();  // The first picture makes much that stays.
    is_unsettled_ = !is_ready_ || choice_.unknown() || choice_.best() < quality_ || (choice_.best() > quality_ && waits_ && !are_slow);
    const bool is_there = is_ready_ && !(unseen && is_unsettled_);
    waits_ = waits_ && !is_there;
    return is_there;
}

void Vista::ask_for_shaders(Quality best, bool is_wanted) {
    const Quality now = is_open_ && best >= quality_ ? quality_ : best;
    std::vector<int> own = own_shaders(now);
    if (best != now) {
        const std::vector<int> others = own_shaders(best);
        own.insert(own.end(), others.begin(), others.end());
    }
    const bool is_urgent = is_wanted || best < quality_;
    shaders_.ask_for(now, best, waits_ ? ShaderTime::kHeldUp : is_urgent ? ShaderTime::kAtRest : ShaderTime::kMoving, own);
}

// Those that only this place has.
std::vector<int> Vista::own_shaders(Quality quality) {
    std::vector<int> shaders = heights_.shaders(quality);
    for (const int shader : grove_.shaders()) shaders.push_back(shader);
    return shaders;
}

// The canvases and shaders for this.
void Vista::fit(const Size& window, Quality quality) {
    if (!is_open_ || quality != quality_) {
        close();
        quality_ = quality;
        shaders_.choose(quality);
        rooms_.use_leaves(is_full(quality));
        rooms_.see_plants_from(kSight);
        // The whole floor is seen at once. Of light and shadow there are fewer pixels: most of the ground is far away, and one sees it from the side.
        constexpr int kRimRows = 2 * 56, kLightWide = 400, kLightHigh = 400, kFineHigh = 640;
        scene_.atlas.high = KeptFloor::kRows * kTile + kRimRows;
        scene_.atlas.light = {kLightWide, is_full(quality) ? kFineHigh : kLightHigh};
        scene_.open(quality);
        scene_.see_plants_from(kSight);
        effects_.open(quality, shaders_.noise());
        weather_.open(quality, shaders_.noise());
        is_ready_ = false;
    }
    if (!is_open_ || window != window_) {
        // The blur looks the same on every screen. This place shows more than a room, so weak graphics processors get a coarser one.
        const double pixel = unit_of(window) * (is_full(quality) ? 1 : quality == Quality::kLight ? 4.0 / 3 : 1.5);
        lens_.close();
        lens_.open(static_cast<int>(std::lround(window.width / pixel)), static_cast<int>(std::lround(window.height / pixel)));
        window_ = window;
        is_ready_ = false;  // Another size can ask for finer pictures.
    }
    heights_.open(quality, unit_of(window));
    grove_.open(quality, unit_of(window), kSight);
    size_ = canvas_for(window, quality, choice_.scale(), most_);
    is_open_ = true;
}

// A portion of what takes long. False if nothing was left to do.
bool Vista::prepare() {
    kept_.open();
    if (heights_.prepare() || rooms_.prepare() || grove_.prepare(rooms_.current()->props) || scene_.prepare(size_)) return true;
    is_ready_ = true;
    has_board_ = false;
    return false;
}

void Vista::close() {
    if (!is_open_) return;
    rooms_.clear();
    lighting_.clear();
    staging_.clear();
    effects_.clear();
    heights_.close();
    grove_.close();
    scene_.close();
    lens_.close();
    is_open_ = is_ready_ = false;
    canvas_ = 0;
}

void Vista::open_wall(bool is_open) {
    if (is_open == kept_.is_wall_open()) return;
    kept_.open_wall(is_open);
    is_ready_ = false;
}

// --- What stands there -----------------------------------------------------------------------------------------------

void Vista::begin_hero() { graphics_.begin_recording(); }

void Vista::end_hero(double x, double y) {
    hero_ = graphics_.end_recording();
    kept_.put_hero(x, y);
}

// All but the hero stay where they are.
void Vista::set_things() {
    const Layer anywhere;
    const auto draw = [&](const Instance& thing) {
        graphics_.begin_recording();
        drawing_.sprite_ext(thing.sprite, thing.image_index, thing.x, thing.y, 1, 1, 0, 0xffffff, 1);
        return graphics_.end_recording();
    };
    if (!has_board_) {
        things_.begin();
        scenery_.clear();
        for (Instance* const thing : kept_.scenery()) {
            Stand stand;
            if (!things_.find_stand(*thing, anywhere, stand)) continue;
            stand.drawing = draw(*thing);
            things_.add(*thing, stand, scenery_);
        }
    }
    stands_ = scenery_;
    for (Stand& stand : stands_) {
        for (const Instance* const thing : kept_.scenery()) {
            if (thing->id == stand.instance) stand.drawing = draw(*thing);
        }
    }
    Instance* const hero = kept_.first(things_.link());
    Stand stand;
    if (hero && hero_.count > 0 && things_.find_stand(*hero, anywhere, stand)) {
        stand.drawing = hero_;
        things_.add(*hero, stand, stands_);
    }
    std::stable_sort(stands_.begin(), stands_.end(), [](const Stand& a, const Stand& b) { return a.level != b.level ? a.level < b.level : a.spot.order < b.spot.order; });
}

// --- The flat pictures -----------------------------------------------------------------------------------------------

// The game's tiles as its rooms show them. They stay on the canvas.
void Vista::lay_board() {
    scene_.begin(KeptFloor::kLeft, KeptFloor::kTop);
    const Laying laying{graphics_, scene_, rooms_, 0};
    constexpr struct {
        int map;
        Atlas::Place floor;
    } kMaps[] = {{RoomTiles::kFloor, Atlas::kUpper}, {RoomTiles::kWater, Atlas::kUpper}, {RoomTiles::kStairs, Atlas::kUpper}, {RoomTiles::kStairsDecor, Atlas::kUpper},
                 {RoomTiles::kWalls, Atlas::kUpper}, {RoomTiles::kDecor, Atlas::kUpper}, {RoomTiles::kHigher, Atlas::kHigher}, {RoomTiles::kHighest, Atlas::kRoof}};
    for (const auto& [map, floor] : kMaps) {
        TileMapThing* const tiles = kept_.find_map(map);
        if (!tiles) continue;
        scene_.begin_flat(floor);
        if (!laying.lay(map, tiles->map, static_cast<float>(KeptFloor::kLeft), static_cast<float>(KeptFloor::kTop), floor)) {
            tiles->map.draw(static_cast<float>(KeptFloor::kLeft), static_cast<float>(KeptFloor::kTop), 0);
        }
        scene_.end_flat();
    }
}

// --- The picture -----------------------------------------------------------------------------------------------------

void Vista::look(const View& view) {
    // Where the lower edge of the picture meets the ground. Crowns reach into it that stand closer to the eye, or beside it.
    constexpr double kBeyond = 96, kCrown = 80;  // so far what stands is drawn in any case, and so far a large crown reaches
    const double turn = std::atan(view.height / 2 / view.away), high = view.away * std::cos(view.tilt * kDegree) + view.z;
    const double eye = view.y + view.away * std::sin(view.tilt * kDegree), south = eye - high * std::tan(view.tilt * kDegree - turn);
    TiltedCamera::Shot shot;
    shot.x = view.x;
    shot.y = view.y;
    shot.z = view.z;
    shot.away = view.away;
    shot.tilt = view.tilt;
    shot.width = view.width;
    shot.height = view.height;
    shot.north = Valley::kNorth;
    shot.south = std::max(std::min(south, Valley::kSouth), KeptFloor::kTop);
    shot.crowns = std::min(eye + kCrown, Valley::kLastTree) - kBeyond;
    scene_.camera.take(shot);
    if (view.play > 0) {
        TiltedCamera game;
        game.x = view.play_x;
        game.y = view.play_y;
        game.aim(0);
        game.widen(view.play_wide, view.play_high);
        scene_.camera = TiltedCamera::between(scene_.camera, game, view.play);
    }
    // The picture of light and shadow shows what the camera sees of the rooms and their rim, and before the hero everything that throws a shadow.
    constexpr double kRimWide = kRim * kTile, kAround = 72, kFirst = KeptFloor::kTop + 48, kLast = Valley::kWoods + 80;
    Atlas& atlas = scene_.atlas;
    const double least = atlas.light.height;  // it is never finer than the game's
    const double top = std::clamp(scene_.camera.north() - kAround, kFirst, kLast - least);
    const double bottom = std::clamp(scene_.camera.south() + kAround, top + least, kLast);
    atlas.above = {static_cast<float>(KeptFloor::kLeft - kRimWide), static_cast<float>(top), static_cast<float>(KeptFloor::kRight + kRimWide), static_cast<float>(bottom)};
    atlas.land = {atlas.above.left, static_cast<float>(kFirst), atlas.above.right, static_cast<float>(kLast)};
}

void Vista::draw(const View& view) {
    if (!is_open_) return;
    while (!is_ready_) prepare();
    view_ = view;
    // Waiting for the graphics processor costs time by itself.
    constexpr int kEvery = 15;
    begun_ = 0;
    if (choice_.wants_time() && quality_ == choice_.best() && ++pictures_ % kEvery == 0) {
        wait();
        begun_ = Stopwatch::now();
    }
    kept_.set_night(static_cast<int>(view.wait), view.strikes > 0.5);
    draw_scene();
    // What was recorded for this picture would be sent with every one after it.
    graphics_.release_recordings();
    hero_ = {};
}

// Reading a pixel waits until the graphics processor is through with everything that was drawn before.
void Vista::wait() {
    uint8_t pixel[4];
    graphics_.read(picture_.application_surface(), {0, 0, 1, 1}, pixel);
}

// Nothing is known about this computer yet. A few pictures that nobody sees tell it, not all at once, because the light in the dark goes on
// breathing. With only one of them at a time the graphics processor would have so little to do that it gets slower to save energy.
void Vista::measure() {
    constexpr double kAtOnce = 0.05, kLongest = 0.3;  // seconds
    const int canvas = graphics_.add_surface(window_.width, window_.height);
    const Rectangle whole{0, 0, static_cast<float>(window_.width), static_cast<float>(window_.height)};
    uint8_t pixel[4];
    if (!canvas_) {
        measured_ = 0;
        draw_scene();  // The first one makes much that stays.
    }
    for (double spent = 0; choice_.unknown() && spent < kAtOnce;) {
        graphics_.read(canvas, {0, 0, 1, 1}, pixel);
        const double begun = Stopwatch::now();
        draw_scene();
        graphics_.set_target(canvas);
        show(whole);
        graphics_.reset_target();
        graphics_.read(canvas, {0, 0, 1, 1}, pixel);
        const double seconds = Stopwatch::now() - begun;
        choice_.add(quality_, seconds);
        spent += seconds;
        measured_ += seconds;
    }
    if (choice_.unknown() && measured_ > kLongest) choice_.decide();
    graphics_.remove_texture(canvas);
}

void Vista::draw_scene() {
    const Graphics::Settings before = graphics_.settings();
    const int64_t time = static_cast<int64_t>(view_.time);
    const bool same_flat = has_board_;
    if (!has_board_) lay_board();
    look(view_);
    // While everything flies by, or stands behind the menu, a weak chip has as many pixels as in the game's own rooms.
    constexpr double kSwift = 0.875;
    const double part = view_.swift > 0 && !is_full(quality_) ? kSwift : 1;
    scene_.set_size({static_cast<int>(std::lround(size_.width * part)), static_cast<int>(std::lround(size_.height * part))});
    if (same_flat) scene_.water.begin(scene_.atlas, rooms_.version());
    set_things();
    has_board_ = true;
    staging_.update(false);
    const Stage& stage = staging_.stage();
    lighting_.see_from(scene_.camera.low());
    lighting_.update(KeptFloor::kLeft, view_.y, time, stage);
    const Instance* const hero = kept_.first(things_.link());
    weather_.step({scene_.camera, grove_.crowns(), view_.time, view_.storm, lighting_.mood().wind, lighting_.flash(), hero ? hero->x : 0, hero ? hero->y : 0, &lighting_.lamps()});
    Scene::Contents contents{stands_, falls_, lighting_, stage, effects_, time, false, hero != nullptr, hero ? hero->x : 0, hero ? hero->y : 0};
    contents.behind = {this, [](void* self) { static_cast<Vista*>(self)->draw_behind(); }};
    contents.same_flat = same_flat;
    contents.rows = size_.height;
    contents.rain = &weather_.rain();
    contents.flying = &weather_.leaves();
    contents.grove = &grove_;
    contents.air = Heights::air(lighting_.night());
    canvas_ = scene_.draw(contents);
    // What is solid has got its place on the canvas now.
    if (!same_flat) {
        scenery_.clear();
        for (const Stand& stand : stands_) {
            if (!stand.type->hero) scenery_.push_back(stand);
        }
    }
    graphics_.set_settings(before);
}

void Vista::draw_behind() {
    const TiltedCamera& camera = scene_.camera;
    const double land = camera.project(camera.x + camera.width() / 2, camera.north(), 0).y / camera.height();
    heights_.draw({camera, lighting_.night(), view_.time, view_.clouds, view_.veil, std::clamp(land, 0.0, 1.0)});
}

void Vista::show(const Rectangle& to) {
    if (!canvas_) return;
    lens_.focus_on(view_.first, view_.last);
    // The light around the torches at the wall, and out of the hole between them
    constexpr double kLights = KeptFloor::kWallY + 24;
    // The lens of the better qualities knows itself what stands before them.
    const double far_away = quality_ == Quality::kSmallest ? 0.5 : 0;
    const double glow = Valley::seen_past(grove_.crowns(), scene_.camera, KeptFloor::kWallX, KeptFloor::kWallY, 40, far_away);
    lens_.draw({canvas_, scene_.camera, lighting_, staging_.stage(), static_cast<int64_t>(view_.time), view_.blur, Heights::air(lighting_.night()), static_cast<float>(glow), kLights}, to);
    if (begun_ > 0) {
        wait();
        choice_.add(quality_, Stopwatch::now() - begun_);
        begun_ = 0;
    }
    const double now = Stopwatch::now();
    if (last_ > 0) choice_.pass(now - last_);
    last_ = now;
}

}  // namespace beyond
