#include "view/vista.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/stopwatch.h"
#include "view/hd_view.h"
#include "view/laying.h"
#include "view/read.h"
#include "view/shader_tools.h"
#include "view/valley.h"
#include "view/window_picture.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180;
// From where the plants are seen: about as the camera does while the title waits.
constexpr PlantSight kSight{0.2559, 0.9667};

}  // namespace

Vista::Vista(World& world, Drawing& drawing, ShaderSet& shaders, QualityChoice& choice)
    : drawing_(drawing), graphics_(drawing.graphics), shaders_(shaders), choice_(choice), kept_(world, drawing),
      rooms_(world, drawing.graphics, &kept_), games_(world.game), things_(world, rooms_, games_), lighting_(world, rooms_), staging_(world, rooms_, lighting_), effects_(world, drawing, rooms_, lighting_),
      heights_(drawing, shaders, find_sprite(world.game, "sNovaPlace_Far")), grove_(drawing.graphics, shaders), scene_(drawing.graphics, shaders, rooms_), lens_(drawing.graphics, shaders) {}

Vista::~Vista() { close(); }

Size Vista::canvas_for(const Size& window, Quality quality, int steps, int most) {
    constexpr double kFiner = 1.5, kFinest = 2160;  // as in fitting.cpp
    double part = std::min(steps / (is_full(quality) ? most : unit_of(window)), 1.0);
    if (quality == Quality::kBest && window.height * part * kFiner <= kFinest) part *= kFiner;
    const auto pixels = [&](int side) { return std::max(static_cast<int>(std::lround(side * part)), 1); };
    return {pixels(window.width), pixels(window.height)};
}

TiltedCamera::Sides Vista::around(const View& view, const Size& window) {
    // In a window that is one pixel wide for a moment the game's picture has no size.
    const double wide = std::max(view.play_wide, 1.0), high = std::max(view.play_high, 1.0), across = TiltedCamera::kWidth / wide, down = TiltedCamera::kHeight / high;
    return {view.play_left * across, view.play_top * down, (window.width - view.play_left - wide) * across, (window.height - view.play_top - high) * down};
}

bool Vista::open(const Size& window, const Size& rooms, int own) {
#ifdef __APPLE__
    if (only_sky_) close();
#endif
    const bool is_there = go_on(window, rooms, own);
    if (waits_) count_loaded();
    return is_there;
}

// Where all has to be made the shaders take about so much of the time, and the first picture with them. Measuring has the rest, and it can ask for more.
void Vista::count_loaded() {
    constexpr double kShaders = 0.7, kFirstPicture = 0.2;
    const bool is_drawn = quality_ == wanted_ && first_.drawings > 0;
    const double drawn = is_drawn ? 1 - static_cast<double>(graphics_.count_held()) / static_cast<double>(first_.drawings) : 0;
    const double window = kShaders * shaders_.share() + kFirstPicture * drawn;
    const double part = helper_ < 1 ? (window + helper_) / 2 : window;
    loaded_ = std::max(loaded_, loaded_before_ + (1 - loaded_before_) * part);
}

bool Vista::go_on(const Size& window, const Size& rooms, int own) {
    const bool is_lost = canvas_ && !has_picture();  // with the context. Nobody sees anything until all of it is back
    const bool is_chosen = own != own_;
    const bool is_turned = is_open_ && !waits_ && was_turned(window_, window);
    if (is_lost) is_ready_ = false;
    // By now some shaders of the pages were made. Where those take that long the full quality would come very much later than the smallest one.
    constexpr int kMore = 40;           // shaders that it has more, counted by their length
    constexpr double kMuchLonger = 15;  // seconds
    if (!is_open_ && !waits_ && shaders_.each() * kMore > kMuchLonger) choice_.expect(Quality::kSmallest);
    if (!waits_ && !is_open_) loaded_ = loaded_before_ = 0;
    waits_ = waits_ || !is_open_;
    most_ = steps_in(rooms);
    // An upright one does, and one where the buttons on the glass leave so little to the page.
    constexpr double kDeep = 1.6;  // times as high as the rooms
    is_deep_ = window.height > window.width || window.height > kDeep * rooms.height;
    title_time_.begin(window);
    choice_.be_careful(shaders_.are_slow());
    choice_.begin(most_, own);
    if (waits_ && is_open_ && choice_.best() > quality_ && shaders_.time_left() > kLongest) put_off();
    const Quality best = waits_ || is_chosen ? choice_.best() : quality_;
    if (std::exchange(wanted_, best) != best) loaded_before_ = loaded_;
    shaders_.ask_for(best, shaders_of(heights_, grove_, best), true);
    // A test does not wait for anything. Everybody else keeps what there is until a picture can be drawn with the other.
    if (!choice_.on() || shaders_.ready(best)) {
        own_ = own;
        if (is_open_ && best == quality_ && shaders_.has_other_light()) shaders_.choose(best);
        fit(window, best, waits_ || is_chosen || window != window_ ? choice_.scale(best) : scale_);
    } else if (waits_) {
        return false;
    } else if (window != window_) {
        fit(window, quality_, choice_.scale(quality_));
    }
    // As much as fits into the time between two pictures. For the player's choice the picture stands still once, and not again and again. So it does when a phone
    // is turned, or the last one would be seen until then, stretched to the other shape.
    const double longest = waits_ ? 0.025 : 0.005, begun = Stopwatch::now();
    while (!is_ready_ && (!choice_.on() || is_lost || is_chosen || is_turned || Stopwatch::now() - begun < longest)) prepare();
    if (!is_ready_ || !waits_) return is_ready_;
    if (try_out()) return false;
    // A link may still be under way. Once it finishes the other context waits here for our choice, even across a second quality.
    constexpr double kLimit = 30;  // seconds of waiting for the helper alone
    if (helper_ == 0 && choice_.on()) {
        if (helper_since_ < 0) helper_since_ = Stopwatch::now();
        if (Stopwatch::now() - helper_since_ < kLimit) return false;
        expired_ = true;
    }
    if (choice_.wants_time()) measure();
    waits_ = choice_.on() && (choice_.wants_time() || choice_.best() != quality_ || choice_.scale() != scale_);
    if (!waits_) {
        measured_ = true;
        if (helper_ < 1 && choice_.on()) {
            if (helper_since_ < 0) helper_since_ = Stopwatch::now();
            waits_ = Stopwatch::now() - helper_since_ < kLimit;
            expired_ = !waits_;
        }
    }
    return !waits_;
}

// Nobody waits that long for something better.
void Vista::put_off() {
    char text[100];
    std::snprintf(text, sizeof text, "%s comes with the next start, because its shaders would take another %.0f seconds", HdView::name_of(choice_.best()), shaders_.time_left());
    news_.push_back(text);
    choice_.put_off();
}

std::vector<int> Vista::shaders_of(Heights& heights, Grove& grove, Quality quality) {
    std::vector<int> shaders = heights.shaders(quality);
    for (const int shader : grove.shaders()) shaders.push_back(shader);
    return shaders;
}

// With as many pixels as there is time for
Size Vista::canvas() const { return title_time_.fit(quality_, canvas_for(window_, quality_, scale_, most_), scale_); }

// The canvases and shaders for this.
void Vista::fit(const Size& window, Quality quality, int scale) {
    if (is_open_ && quality == quality_ && window == window_ && scale == scale_) return;
    if (!is_open_ || quality != quality_) {
        clear();
        quality_ = quality;
        shaders_.choose(quality);
        rooms_.use({is_full(quality), is_full(quality), quality == Quality::kSmallest});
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
        first_ = {};
        measured_ = false;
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
    scale_ = scale;
    size_ = canvas();
    time_ = {};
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
    clear();
    waits_ = measured_ = expired_ = false;
    helper_since_ = -1;
}

void Vista::clear() {
    if (!is_open_) return;
    graphics_.send_held();
#ifdef __APPLE__
    if (only_sky_) {
        if (canvas_) graphics_.remove_texture(canvas_);
        night_.clear();
        only_sky_ = false;
    }
#endif
    show_part({});
    between_.clear();
    forest_.stop();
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
#ifdef __APPLE__
    if (only_sky_) return;
#endif
    if (is_open == kept_.is_wall_open()) return;
    kept_.open_wall(is_open);
    is_ready_ = false;
}

// --- What stands there -----------------------------------------------------------------------------------------------

// His lantern and what burns in it are pieces of their own, as in the rooms (HdView::leave_out).
void Vista::begin_hero() {
    hero_.clear();
    piece_ = Things::kItself;
    drawing_.filter = {[](void* self, int sprite, double, double) {
                           static_cast<Vista*>(self)->turn_to(sprite);
                           return false;
                       }, this};
    graphics_.begin_recording();
}

void Vista::turn_to(int sprite) {
    const Instance* const hero = kept_.first(things_.link());
    const Things::Piece piece = hero ? things_.gear_of(things_.type_of(*hero), sprite) : Things::kItself;
    if (piece == piece_) return;
    hero_.push_back({graphics_.end_recording(), piece_});
    graphics_.begin_recording();
    piece_ = piece;
}

void Vista::end_hero(double x, double y, const Value& light) {
    hero_.push_back({graphics_.end_recording(), piece_});
    drawing_.filter = {};
    kept_.put_hero(x, y, light);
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
    if (hero && !hero_.empty() && things_.find_stand(*hero, anywhere, stand)) {
        for (const Drawn& drawn : hero_) {
            if (drawn.drawing.count == 0) continue;
            stand.drawing = drawn.drawing;
            if (drawn.piece == Things::kItself) things_.add(*hero, stand, stands_);
            else things_.add_gear(stand, drawn.piece, stands_);
        }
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
    const double turn = std::atan((view.height / 2 + view.up) / view.away), high = view.away * std::cos(view.tilt * kDegree) + view.z;
    const double eye = view.y + view.away * std::sin(view.tilt * kDegree), south = eye - high * std::tan(view.tilt * kDegree - turn);
    TiltedCamera::Shot shot;
    shot.x = view.x;
    shot.y = view.y;
    shot.z = view.z;
    shot.away = view.away;
    shot.tilt = view.tilt;
    shot.width = view.width;
    shot.height = view.height;
    shot.up = view.up;
    shot.north = Valley::kNorth;
    shot.south = std::max(std::min(south, Valley::kSouth), KeptFloor::kTop);
    shot.crowns = std::min(eye + kCrown, Valley::kLastTree) - kBeyond;
    scene_.camera.take(shot);
    if (view.play > 0) {
        TiltedCamera game;
        game.aim(0);
        game.look_at(view.play_x, view.play_y);
        game.show_beside(around(view, window_));
        scene_.camera = TiltedCamera::between(scene_.camera, game, view.play);
    }
    // The picture of light and shadow shows what the camera sees of the rooms and their rim, and before the hero everything that throws a shadow.
    constexpr double kRimWide = kRim * kTile, kAround = 72, kFirst = KeptFloor::kTop + 48;
    const double last = is_deep_ ? Valley::kSlopes - 48 : Valley::kWoods + 80;
    Atlas& atlas = scene_.atlas;
    const double least = atlas.light.height;  // it is never finer than the game's
    const double top = std::clamp(scene_.camera.north() - kAround, kFirst, last - least);
    const double bottom = std::clamp(scene_.camera.south() + kAround, top + least, last);
    atlas.above = {static_cast<float>(KeptFloor::kLeft - kRimWide), static_cast<float>(top), static_cast<float>(KeptFloor::kRight + kRimWide), static_cast<float>(bottom)};
    atlas.land = {atlas.above.left, static_cast<float>(kFirst), atlas.above.right, static_cast<float>(last)};
}

void Vista::draw(const View& view) {
    if (!is_open_) return;
#ifdef __APPLE__
    if (only_sky_) return draw_sky(view);
#endif
    while (!is_ready_) prepare();
    moves_ = has_board_ && view.time == view_.time + 1;
    view_ = view;
    // A window that is a pixel high for a moment, while somebody pulls it, shows the place drawn out, and not a hundred thousand trees on each side
    constexpr double kMost = 8;
    view_.width = std::min(view.width, kMost * view.height);
    view_.height = std::min(view.height, kMost * view.width);
    kept_.set_night(static_cast<int>(view.wait), view.strikes > 0.5);
    draw_scene();
    // What was recorded for this picture would be sent with every one after it.
    if (!moves_ || !part_.goes_on) graphics_.release_recordings();
    hero_.clear();
}

// The last picture once more, on a canvas as large as the window
void Vista::draw_on(int canvas) {
    draw_scene();
    graphics_.set_target(canvas);
    project({0, 0, static_cast<float>(window_.width), static_cast<float>(window_.height)});
    graphics_.reset_target();
}

// The first picture in a quality, where nobody sees it: some drivers do the last work on their shaders only then, which took one PC 3 seconds. In portions the
// light in the dark goes on breathing. True as long as something is left of it.
bool Vista::try_out() {
    constexpr double kPortion = 0.025;  // seconds
    if (!choice_.on() || first_.is_through) return false;
    const double begun = Stopwatch::now();
    if (first_.drawings == 0) {
        const int canvas = graphics_.add_surface(window_.width, window_.height);
        graphics_.hold_back();
        draw_on(canvas);
        graphics_.end_holding();
        graphics_.remove_texture(canvas);
        first_.drawings = graphics_.count_held();
    }
    bool goes_on = graphics_.send_portion(kPortion);
    // The first step outside has its own lens, shadows and status display. Let the driver see those here too.
    if (!goes_on && !shaders_.leaves_forest()) goes_on = forest_.work(quality_, FirstUses::kForest, shaders_.all_asked_for(), kPortion, shaders_.are_bright());
    const double seconds = Stopwatch::now() - begun;
    first_.portions++;
    first_.seconds += seconds;
    first_.longest = std::max(first_.longest, seconds);
    if (goes_on) return true;
    forest_.stop();
    first_.is_through = true;
    time_.add(first_.seconds);
    char text[120];
    std::snprintf(text, sizeof text, "the first picture in %s took %.2f seconds in %d portions, the longest of them %.3f", HdView::name_of(quality_), first_.seconds, first_.portions, first_.longest);
    news_.push_back(text);
    return false;
}

// Seconds for the last picture, so many times one right after the other. Reading a pixel waits until the graphics chip is through with everything that was
// drawn before.
double Vista::time_of(int pictures, int canvas) {
    uint8_t pixel[4];
    graphics_.read(canvas, {0, 0, 1, 1}, pixel);
    const double begun = Stopwatch::now();
    for (int i = 0; i < pictures; i++) {
        draw_on(canvas);
        graphics_.submit();
    }
    graphics_.read(canvas, {0, 0, 1, 1}, pixel);
    return Stopwatch::now() - begun;
}

// Not all of them at once, because the light in the dark goes on breathing.
void Vista::time_pictures(SteadyTime& times) {
    constexpr double kAtOnce = 0.05;  // seconds
    const int canvas = graphics_.add_surface(window_.width, window_.height);
    for (double spent = 0; !times.is_known() && spent < kAtOnce;) {
        const double seconds = time_of(1, canvas);
        times.add(seconds);
        spent += seconds;
    }
    graphics_.remove_texture(canvas);
}

// If one took so long
double Vista::without_waits(double seconds) {
    const int canvas = graphics_.add_surface(window_.width, window_.height);
    const double alone = time_without_waits(seconds, QualityChoice::kMost, [&](int pictures) { return time_of(pictures, canvas); });
    graphics_.remove_texture(canvas);
    return alone;
}

// How long a picture takes on this computer.
void Vista::measure() {
    time_pictures(time_);
    if (!time_.is_known()) return;
    std::string text = std::string("measured ") + HdView::name_of(quality_) + " with " + std::to_string(size_.width) + " x " + std::to_string(size_.height) + " pixels:";
    const auto add = [&](const char* before, double seconds) {
        char part[60];
        std::snprintf(part, sizeof part, "%s %.1f", before, seconds * 1000);
        text += part;
    };
    for (const double seconds : time_.parts()) add("", seconds);
    const double alone = without_waits(time_.seconds()), rooms = title_time_.judge(quality_, size_, scale_, alone);
    text += " milliseconds for a picture";
    add(", without waits", alone);
    if (!title_time_.is_usual()) add(", and for the rooms", rooms);
    add(". The first one took", time_.first());
    news_.push_back(text);
    choice_.judge(quality_, scale_, rooms, title_time_.larger());
    size_ = canvas();
    if (size_ != canvas_for(window_, quality_, scale_, most_)) news_.push_back("the title gets " + std::to_string(size_.width) + " x " + std::to_string(size_.height) + " pixels");
    time_ = {};
}

void Vista::draw_scene() {
    const Graphics::Settings before = graphics_.settings();
    const int64_t time = static_cast<int64_t>(view_.time);
    const bool same_flat = has_board_;
    if (!has_board_) lay_board();
    look(view_);
    // While everything flies by, or stands behind the menu, a weak chip has about as many pixels as in the game's own rooms, and never fewer rows.
    constexpr double kSwift = 0.875, kRows = TiltedCamera::kHeight;
    const double part = view_.swift > 0 && !is_full(quality_) ? std::clamp(kRows / size_.height, kSwift, 1.0) : 1;
    scene_.set_size({static_cast<int>(std::lround(size_.width * part)), static_cast<int>(std::lround(size_.height * part))});
    if (same_flat) scene_.water.begin(scene_.atlas, rooms_.version());
    set_things();
    has_board_ = true;
    staging_.update(false, lighting_.lamps());
    const Stage& stage = staging_.stage();
    const Instance* const hero = kept_.first(things_.link());
    Heroes heroes;
    if (hero) heroes.add(0, hero->x, hero->y);
    lighting_.heroes = heroes;
    lighting_.see_from(scene_.camera.low());
    lighting_.update(KeptFloor::kLeft, view_.y, time, stage);
    weather_.step({scene_.camera, grove_.crowns(), view_.time, view_.storm, lighting_.mood().wind, lighting_.flash(), hero ? hero->x : 0, hero ? hero->y : 0, &lighting_.lamps(),
                   rooms_.level().season_of_the_year()});
    if (!moves_ || !part_.glides) between_.clear();
    else {
        Between::number(stands_);
        between_.learn(stands_, scene_.camera, stage, 1);
    }
    draw_part(same_flat, false);
    // What is solid has got its place on the canvas now. The hero and his lantern come anew with every picture, and what was recorded of them is gone then.
    if (!same_flat) {
        scenery_.clear();
        for (const Stand& stand : stands_) {
            if (!stand.type->hero && !stand.type->held) scenery_.push_back(stand);
        }
    }
    graphics_.set_settings(before);
}

// The scripts draw the place once and later put it behind the words. Keep those words only when the place itself reached the window.
void Vista::show_part(const ShownPart& part) {
    part_ = part;
    moves_ = shown_ = false;
    early_ = 0;
    place_.reset();
}

void Vista::look_back(float early) {
    between_.look_back(early, stands_, scene_.camera);
    lighting_.look_back(early);
    weather_.look_back(lighting_.flash() ? 0 : early);
}

void Vista::draw_part(bool same_flat, bool again) {
    early_ = moves_ && part_.glides ? static_cast<float>(std::clamp(1 - part_.much, 0.0, 1.0)) : 0;
    if (early_ > 0) look_back(early_);
    const Stage& stage = early_ > 0 ? between_.stage() : staging_.stage();
    Scene::Contents contents{stands_, falls_, lighting_, stage, effects_, static_cast<int64_t>(view_.time), false, lighting_.heroes};
    contents.behind = {this, [](void* self) { static_cast<Vista*>(self)->draw_behind(); }};
    contents.same_flat = same_flat;
    contents.again = again;
    contents.early = early_;
    contents.rows = size_.height;
    contents.rain = &weather_.rain();
    contents.flying = &weather_.leaves();
    contents.grove = &grove_;
    contents.air = air();
    canvas_ = scene_.draw(contents);
    if (early_ > 0) look_back(0);
}

bool Vista::draw_again(double much) {
    if (!place_ || !graphics_.has_rest()) return false;
    const Graphics::Settings before = graphics_.settings();
    part_.much = much;
    draw_part(true, true);
    graphics_.set_settings(*place_);
    project(to_);
    graphics_.draw_rest(rest_);
    graphics_.set_settings(before);
    return true;
}

#ifdef __APPLE__
// On a driver that takes minutes for the ground and the trees, look over them. Only the distant castle, the banks of mist and the sky draw here.
bool Vista::open_sky(const Size& window) {
    if (!only_sky_) close();
    if (window_ != window || !only_sky_) {
        if (canvas_) graphics_.remove_texture(canvas_);
        window_ = window;
        const double scale = std::min(1.0, 640.0 / std::max(window.width, window.height));
        size_ = {std::max(1, static_cast<int>(window.width * scale)), std::max(1, static_cast<int>(window.height * scale))};
        canvas_ = graphics_.add_surface(size_.width, size_.height);
        quality_ = Quality::kLight;
        shaders_.prepare_noise();
        heights_.open(quality_, unit_of(size_));
        is_open_ = only_sky_ = true;
    }
    while (heights_.prepare()) {}
    return true;
}

void Vista::draw_sky(const View& view) {
    const Graphics::Settings before = graphics_.settings();
    night_.update(static_cast<int>(view.wait), view.strikes > 0.5);
    View far = view;
    const double aspect = static_cast<double>(window_.width) / window_.height;
    far.height = std::clamp(470.0 / aspect, 420.0, 660.0);
    far.width = far.height * aspect;
    far.tilt = 96;
    far.x = 930 + (view.x - 908) * 0.42;
    far.y = 760 + (view.y - 1446) * 0.25;
    far.z = far.height * 1.33 + (view.z - 127) * 0.40;
    far.up = 0;
    look(far);
    const TiltedCamera& camera = scene_.camera;
    graphics_.set_target(canvas_);
    graphics_.clear(0xff000000);
    graphics_.set_colour_writes(true, true, true, false);
    graphics_.set_view(0, 0, static_cast<float>(camera.width()), static_cast<float>(camera.height()), {0, 0, size_.width, size_.height});
    heights_.draw({camera, night_, view.time, view.clouds, view.veil, 1, lighting_.fireworks(), lighting_.burning().steady(), aspect,
                   {view.name_x, view.name_y, view.name_wide, view.name_high}});
    graphics_.reset_target();
    graphics_.set_settings(before);
}
#endif

void Vista::draw_behind() {
    const TiltedCamera& camera = scene_.camera;
    const double aspect = static_cast<double>(window_.width) / std::max(window_.height, 1);
    heights_.draw({camera, lighting_.night(), view_.time - early_, view_.clouds, view_.veil, std::clamp(Valley::first_row(camera), 0.0, 1.0), lighting_.fireworks(), lighting_.burning().steady(), aspect,
                   {view_.name_x, view_.name_y, view_.name_wide, view_.name_high}});
}

void Vista::show(const Rectangle& to) {
    if (!canvas_) return;
#ifdef __APPLE__
    if (only_sky_) {
        const Graphics::Settings before = graphics_.settings();
        graphics_.set_blending(false);
        graphics_.set_filter(true);
        put_picture(graphics_, canvas_, to);
        graphics_.set_settings(before);
        return;
    }
#endif
    shown_ = true;
    if (can_glide() && part_.goes_on) {
        place_ = graphics_.settings();
        to_ = to;
    }
    project(to);
    if (place_) rest_ = graphics_.keep_rest();
}

void Vista::project(const Rectangle& to) {
    if (early_ > 0) look_back(early_);
    graphics_.set_bright(graphics_.target(), shaders_.are_bright());
    // It gives way to the game's lens as well. In the first picture of that the hero comes in at the lower edge, so everything is sharp down to there.
    const Lens::Rows game = Lens::within(around(view_, window_), {0.27, 1}, view_.full_view);
    const auto on_its_way = [&](double own, double other) { return own + (other - own) * view_.play; };
    lens_.focus_on({on_its_way(view_.first, game.first), on_its_way(view_.last, game.last), on_its_way(Lens::Rows().way, game.way)});
    // The light around the torches at the wall, and out of the hole between them
    constexpr double kLights = KeptFloor::kWallY + 24;
    // The lens of the better qualities knows itself what stands before them.
    const double far_away = quality_ == Quality::kSmallest ? 0.5 : 0;
    const double glow = Valley::seen_past(grove_.crowns(), scene_.camera, KeptFloor::kWallX, KeptFloor::kWallY, 40, far_away);
    Lens::Sources from{canvas_, scene_.camera, lighting_, staging_.stage(), static_cast<int64_t>(view_.time), view_.blur, air(), static_cast<float>(glow), kLights};
    from.early = early_;
    if (quality_ == Quality::kSmallest && scale_ < kLeastSteps) from.enlarged = {1, 1};
    lens_.draw(from, to);
    if (early_ > 0) look_back(0);
    if (view_.play <= 0) return;
    const auto pixels = [](double number) { return static_cast<int>(std::lround(number)); };
    const Placing placing{window_, pixels(view_.play_left), pixels(view_.play_top), {pixels(view_.play_wide), pixels(view_.play_high)}};
    darken_beside(graphics_, placing, Placing::most(), to, static_cast<float>(view_.play), view_.full_view);
}

}  // namespace beyond
