#include "view/vista.h"

#include <algorithm>
#include <cmath>

#include "core/stopwatch.h"
#include "view/place_parts.h"
#include "view/read.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/sky_shaders.h"
#include "world/world.h"

namespace beyond {

namespace {

namespace parts = place_parts;

constexpr double kDegree = 3.14159265358979323846 / 180;

int find_sprite(const Game& game, std::string_view name) {
    for (size_t sprite = 0; sprite < game.sprites.size(); sprite++) {
        if (game.sprites[sprite].name == name) return static_cast<int>(sprite);
    }
    return -1;
}

// How far away from the middle the picture shows something at a depth like that of the castle, and the rows between that and the bottom.
struct Seen {
    double half_width, south;
};
Seen seen_by(const Vista::View& view) {
    // The lower edge of the picture meets the ground here.
    const double turn = std::atan(view.height / 2 / view.away), high = view.away * std::cos(view.tilt * kDegree) + view.z;
    const double south = view.y + view.away * std::sin(view.tilt * kDegree) - high * std::tan(view.tilt * kDegree - turn);
    return {view.width / 2 * 1.12 + 20, south};
}

// So many pixels of the flat pictures are one of the game. With more of them than the window shows they would shimmer.
float fine_for(const Size& window) { return static_cast<float>(std::clamp(Vista::unit_of(window) * 0.85, 1.5, double{parts::kPlaceFine})); }

float wind_of(const Vista::View& view) { return static_cast<float>(0.7 + 1.2 * view.storm); }

float flicker(double time, double own) {
    return static_cast<float>(1 + 0.05 * std::sin(time * 0.31 + own * 2.1) + 0.04 * std::sin(time * 0.53 + own * 4.7) + 0.02 * std::sin(time * 1.13 + own));
}

}  // namespace

Vista::Vista(World& world, Drawing& drawing, Picture& picture, ShaderSet& shaders, QualityChoice& choice)
    : drawing_(drawing), graphics_(drawing.graphics), picture_(picture), shaders_(shaders), choice_(choice), rooms_(world, drawing.graphics), lighting_(world, rooms_),
      effects_(world, drawing, rooms_, lighting_), scene_(drawing.graphics, shaders, rooms_), lens_(drawing.graphics, shaders), backdrop_(drawing, shaders),
      torches_(castle_torches()), windows_(castle_windows()), ground_sprite_(find_sprite(world.game, "sNovaPlace")), sky_sprite_(find_sprite(world.game, "sNovaPlace_Sky")) {
    figure_.kind = ThingType::kStanding;
    figure_.matter = Matter::kFigure;
    figure_.casts = true;
    fire_.matter = Matter::kFire;
}

Vista::~Vista() { close(); }

Size Vista::canvas_for(const Size& window, Quality quality, int steps) {
    constexpr double kFiner = 1.5, kFinest = 2160;  // as in fitting.cpp
    double part = std::min(steps / (is_full(quality) ? steps_in(window) : unit_of(window)), 1.0);
    if (quality == Quality::kBest && window.height * part * kFiner <= kFinest) part *= kFiner;
    const auto pixels = [&](int side) { return std::max(static_cast<int>(std::lround(side * part)), 1); };
    return {pixels(window.width), pixels(window.height)};
}

bool Vista::open(const Size& window, int own, bool unseen) {
    const bool may_change = unseen || is_unsettled_ || !is_open_ || window != window_ || own != own_, are_slow = shaders_.are_slow(), was_open = is_open_;
    waits_ = waits_ || !was_open;
    choice_.be_careful(are_slow);
    if (may_change) choice_.begin(steps_in(window), own);
    ask_for_shaders(choice_.best(), own > 0);
    if (!may_change) return true;
    // A test does not wait for anything. Everybody else keeps what there is until a picture can be drawn with the other.
    if (!choice_.on() || shaders_.ready(choice_.best())) {
        own_ = own;
        fit(window, choice_.best());
        if (choice_.unknown()) measure();
        else if (was_open && !canvas_) draw_scene();  // The first picture makes much that stays.
    } else if (is_open_ && window != window_) {
        fit(window, quality_);
    }
    is_unsettled_ = choice_.unknown() || choice_.best() < quality_ || (choice_.best() > quality_ && waits_ && !are_slow);
    const bool is_there = is_open_ && !(unseen && is_unsettled_);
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
    static const std::string kVertex = std::string(kPrecision) + kGleamVertex, kFragment = std::string(kPrecision) + kGleamFragment;
    if (gleam_ < 0) gleam_ = graphics_.add_shader("gleam", kVertex.c_str(), kFragment.c_str());
    std::vector<int> shaders = backdrop_.shaders(quality);
    shaders.push_back(gleam_);
    return shaders;
}

// The canvases and shaders for this.
void Vista::fit(const Size& window, Quality quality) {
    if (!is_open_ || quality != quality_) {
        close();
        quality_ = quality;
        shaders_.choose(quality);
        scene_.open(quality);
        scene_.see_plants_from(Clearing::kSight);
        weather_.open(quality, shaders_.noise());
        rooms_.show(Clearing::build(graphics_, quality));
        has_board_ = false;
    }
    if (!is_open_ || window != window_) {
        // The blur looks the same on every screen. This place shows more than a room, so weak graphics processors get a coarser one.
        const double pixel = unit_of(window) * (is_full(quality) ? 1 : 4.0 / 3);
        lens_.close();
        lens_.open(static_cast<int>(std::lround(window.width / pixel)), static_cast<int>(std::lround(window.height / pixel)));
        backdrop_.open(quality, sky_sprite_, unit_of(window));
        scene_.refine(fine_for(window));
        has_board_ = false;
        window_ = window;
    }
    size_ = canvas_for(window, quality, choice_.scale());
    is_open_ = true;
}

void Vista::close() {
    if (!is_open_) return;
    rooms_.clear();
    lighting_.clear();
    scene_.close();
    lens_.close();
    backdrop_.close();
    is_open_ = false;
    canvas_ = 0;
}

// --- The flat pictures -----------------------------------------------------------------------------------------------

// All pictures that the stage and the castle show. They stay on the canvas.
void Vista::lay_board() {
    scene_.begin(0, 0);
    scene_.atlas.x = scene_.atlas.y = 0;
    const auto part = [&](Atlas::Place place, double left) {
        scene_.begin_flat(place);
        constexpr double kFine = parts::kPlaceFine;
        graphics_.set_filter(true);
        drawing_.sprite_part_ext(ground_sprite_, 0, left * kFine, 0, Atlas::kWidth * kFine, Atlas::kHeight * kFine, 0, 0, 1 / kFine, 1 / kFine, 0xffffff, 1);
        scene_.end_flat();
    };
    part(Atlas::kLower, 0);
    part(Atlas::kUpper, 0);
    part(Atlas::kOverhead, Atlas::kWidth);
}

// --- What stands there -----------------------------------------------------------------------------------------------

void Vista::begin_hero() { graphics_.begin_recording(); }

void Vista::end_hero(double feet_x, double feet_y, double lamp_aside, double lamp_high) {
    Stand& stand = hero_;
    stand = {};
    stand.type = &figure_;
    stand.level = kLevelUpper;
    stand.drawing = graphics_.end_recording();
    stand.x = stand.middle = feet_x;
    stand.y = feet_y;
    stand.spot.y = stand.spot.foot = stand.spot.order = feet_y;
    stand.spot.z = Clearing::ground(feet_x, feet_y);
    stand.touch = {feet_x, feet_y, 7, 0};
    stand.casts = true;
    lamp_x_ = feet_x + lamp_aside;
    lamp_y_ = feet_y;
    lamp_z_ = stand.spot.z + lamp_high;
}

void Vista::add_fire(double x, double y, double z) {
    // Standing::draw_flame() puts it on a torch of the game, whose fire stands behind and above its foot.
    constexpr double kBehind = 6, kAbove = 8;
    Stand stand;
    stand.type = &fire_;
    stand.level = kLevelUpper;
    stand.middle = stand.x = x;
    stand.y = y;
    stand.spot.y = y + kBehind;
    stand.spot.order = stand.spot.foot = y;
    stand.spot.z = z - kAbove;
    stand.burns = true;
    stands_.push_back(stand);
}

// --- Its light -------------------------------------------------------------------------------------------------------

void Vista::light(const View& view) {
    Mood mood = mood_of_the_title();
    const float open = static_cast<float>(view.open), flash = static_cast<float>(view.flash), storm = static_cast<float>(view.storm);
    mood.key = Colour{0.40f, 0.50f, 0.72f} * (0.20f + 0.46f * open) + Colour{1.9f, 2.2f, 2.7f} * flash;
    mood.ambient = Colour{0.125f, 0.165f, 0.300f} * (0.85f + 0.15f * open) + Colour{0.35f, 0.42f, 0.55f} * flash;
    mood.haze_strength = 0.10f + 0.12f * storm;
    mood.beam_strength = 0.02f + 0.08f * open * (1 - storm);
    mood.mist = 0.10f + 0.12f * storm;
    mood.wind = wind_of(view);
    mood.corners = 0.42f;
    std::vector<Lamp> lamps;
    const float strong = static_cast<float>(view.lamps);
    const auto add = [&](double x, double y, double z, double reach, const Colour& colour, float halo, bool flame, bool casts, double own) {
        Lamp lamp;
        lamp.x = static_cast<float>(x);
        lamp.y = static_cast<float>(y);
        lamp.z = static_cast<float>(z);
        lamp.reach = static_cast<float>(reach);
        lamp.colour = colour * (strong * flicker(view.time, own));
        lamp.halo = halo * strong;
        lamp.flame = flame;
        lamp.casts = casts;
        lamps.push_back(lamp);
    };
    if (lamp_z_ > 0) add(lamp_x_, lamp_y_ + 4, lamp_z_ + 14, 104, {1.60f, 1.00f, 0.44f}, 0.30f, false, true, 0.3);
    for (const Torch& torch : torches_) {
        add(torch.x, torch.y + 3, torch.z + 8, torch.large ? 96 : 74, torch.large ? Colour{1.75f, 1.02f, 0.44f} : Colour{1.35f, 0.78f, 0.34f},
            torch.large ? 0.34f : 0.26f, true, torch.large, torch.x);
    }
    constexpr float kDamp = 0.35f;
    lighting_.set(mood, kDamp, lamps, static_cast<int64_t>(view.time));
}

// --- The picture -----------------------------------------------------------------------------------------------------

void Vista::look(const View& view) {
    const Seen seen = seen_by(view);
    TiltedCamera::Shot shot;
    shot.x = view.x;
    shot.y = view.y;
    shot.z = view.z;
    shot.away = view.away;
    shot.tilt = view.tilt;
    shot.width = view.width;
    shot.height = view.height;
    shot.north = 0;
    shot.south = std::clamp(seen.south, 200.0, Clearing::kSouth);
    scene_.camera.take(shot);
    home_ = scene_.camera;
    TiltedCamera::Shot home = shot;
    const View first;
    home.x = first.x;
    home.y = first.y;
    home.z = first.z;
    home.tilt = first.tilt;
    home.away = first.away;
    home_.take(home);
    // The pictures of light and shadow show all of it, and no more.
    const double top = 40, times = std::max({seen.half_width * 2 / Atlas::kWidth, (shot.south + 16 - top) / Atlas::kHeight, 1.0});
    Atlas& atlas = scene_.atlas;
    atlas.x = atlas.y = 0;
    // In whole steps, so that nothing crawls when the camera moves.
    constexpr double kStep = 16;
    const double left = std::round((view.x - times * Atlas::kWidth / 2) / kStep) * kStep;
    atlas.above = {static_cast<float>(left), static_cast<float>(top), static_cast<float>(left + times * Atlas::kWidth), static_cast<float>(top + times * Atlas::kHeight)};
}

void Vista::draw(const View& view) {
    if (!is_open_) return;
    view_ = view;
    // Waiting for the graphics processor costs time by itself.
    constexpr int kEvery = 15;
    begun_ = 0;
    if (choice_.wants_time() && quality_ == choice_.best() && ++pictures_ % kEvery == 0) {
        wait();
        begun_ = Stopwatch::now();
    }
    look(view_);
    weather_.step({scene_.camera, view.time, view.storm, wind_of(view), view.flash > 0.6, hero_.x, hero_.y, &lighting_.lamps()});
    draw_scene();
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
    const bool same_flat = has_board_;
    if (!has_board_) lay_board();
    has_board_ = true;
    look(view_);
    light(view_);
    scene_.set_size(size_);
    scene_.water.begin(scene_.atlas, rooms_.version());
    fill_moat();

    stands_.clear();
    if (hero_.drawing.count > 0) stands_.push_back(hero_);
    for (const Torch& torch : torches_) add_fire(torch.x, torch.y - 1, torch.z - 2);
    std::stable_sort(stands_.begin(), stands_.end(), [](const Stand& a, const Stand& b) { return a.level != b.level ? a.level < b.level : a.spot.order < b.spot.order; });
    Scene::Contents contents{stands_, falls_, lighting_, stage_, effects_};
    contents.time = static_cast<int64_t>(view_.time);
    contents.behind = {this, [](void* self) { static_cast<Vista*>(self)->draw_behind(); }};
    contents.on_lower = {this, [](void* self) { static_cast<Vista*>(self)->draw_gleams(); }};
    contents.same_flat = same_flat;
    contents.rain = &weather_.rain();
    contents.flying = &weather_.leaves();
    canvas_ = scene_.draw(contents);
    graphics_.set_settings(before);
}

// Its water ends at the wall and at the feet of the towers. A pond alone would be a rectangle.
void Vista::fill_moat() {
    constexpr double kFoam = 5.5;   // pixels of the canvas for water, by which its foam lies south of where it begins (water_shaders.h)
    constexpr double kStep = 3, kOpen = 72, kWest = Clearing::kWest - 88, kEast = Clearing::kEast + 88;  // south of that nothing stands in it
    const Atlas& atlas = scene_.atlas;
    const double shift = kFoam * static_cast<double>(atlas.above.right - atlas.above.left) / Atlas::kWidth;
    if (scene_.water.wants_shapes()) {
        static const std::vector<CastleTower> towers = castle_towers();
        const auto north = [&](double x) {
            double row = Castle::kFront;
            for (const CastleTower& tower : towers) {
                const double aside = x - tower.x;
                if (std::fabs(aside) < tower.radius) row = std::max(row, tower.y + std::sqrt(tower.radius * tower.radius - aside * aside));
            }
            return row - shift;
        };
        graphics_.begin_recording();
        const Graphics::Plain plain = graphics_.plain();
        for (double x = kWest; x < kEast; x += kStep) {
            Vertex* const corner = graphics_.quads(1, plain.texture);
            const auto put = [&](int i, double at_x, double at_y) { corner[i] = {static_cast<float>(at_x), static_cast<float>(at_y), 0xffffffff, plain.u, plain.v}; };
            put(0, x, north(x));
            put(1, x + kStep, north(x + kStep));
            put(2, x + kStep, kOpen + 1);
            put(3, x, kOpen + 1);
        }
        scene_.water.add(RoomTiles::kWaterLower, graphics_.end_recording());
    }
    scene_.water.add_pond(false, {static_cast<float>(kWest), static_cast<float>(kOpen), static_cast<float>(kEast), static_cast<float>(Clearing::kBank + 6)}, Liquid::kBlue);
}

void Vista::draw_behind() {
    Backdrop::Weather weather;
    weather.open = view_.open;
    weather.moon = view_.moon;
    weather.flash = view_.flash;
    weather.bolt = view_.bolt;
    weather.bolt_at = view_.bolt_at;
    weather.strike = static_cast<int>(view_.strike);
    weather.time = view_.time;
    const TiltedCamera& camera = scene_.camera;
    backdrop_.draw(camera, home_, weather);
    // From the foot of the wall on there is a floor, which is as sharp as the row in which one sees it.
    if (!shaders_.has(ShaderSet::kBack) || !shaders_.has_rows()) return;
    const float wide = static_cast<float>(camera.width()), high = static_cast<float>(camera.height());
    const float from = std::clamp(static_cast<float>(camera.project(view_.x, Castle::kFront - 4, kLowerFloor).y), 0.0f, high);
    graphics_.set_blending(false);
    graphics_.set_colour_writes(false, false, false, true);
    graphics_.set_shader(shaders_[ShaderSet::kBack]);
    put_part(graphics_, graphics_.plain().texture, {0, from, wide, high}, {0, from / high, 1, 1});
    graphics_.set_shader(-1);
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_blending(true);
}

// The torches and the lit windows, seen in the water below them.
void Vista::draw_gleams() {
    graphics_.set_matrix(Graphics::kView, scene_.camera.ground(kLowerFloor));
    graphics_.set_matrix(Graphics::kProjection, scene_.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 2, 1, 2);
    graphics_.set_shader(gleam_);
    put(graphics_, "Time", {static_cast<float>(std::fmod(view_.time, 100000)), quality_ == Quality::kSmallest ? 0.5f : 1.0f});
    constexpr float kEnd = static_cast<float>(Clearing::kBank);
    const auto add = [&](double x, double y, const Colour& colour, bool on_wall) {
        const auto byte = [](float part) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0f, 1.0f) * 255)); };
        const uint32_t tint = byte(colour.red) | byte(colour.green) << 8 | byte(colour.blue) << 16 | (on_wall ? 0xff000000u : 0u);
        const float middle = static_cast<float>(x), top = static_cast<float>(y), wide = on_wall ? 64 : 22;
        Vertex* const corner = graphics_.quads(1, graphics_.plain().texture);
        for (int i = 0; i < 4; i++) {
            const bool right = i == 1 || i == 2, low = i > 1;
            corner[i] = {middle + (right ? wide : -wide), low ? kEnd : top, tint, right ? wide : -wide, low ? 1.0f : 0.0f};
        }
    };
    const float strong = static_cast<float>(view_.lamps);
    constexpr double kFoot = 3.5;  // from the torch back to the foot of its wall
    for (const Torch& torch : torches_) add(torch.x, torch.y - kFoot, Colour{0.95f, 0.50f, 0.17f} * (strong * flicker(view_.time * 0.7, torch.x + 5) * (torch.large ? 0.80f : 0.62f)), true);
    for (const LitWindow& window : windows_) add(window.x, window.y + 1, Colour{0.60f, 0.36f, 0.12f} * (0.45f * strong), false);
    graphics_.set_shader(-1);
}

void Vista::show(const Rectangle& to) {
    if (!canvas_) return;
    lens_.focus_on(view_.first, view_.last);
    lens_.draw({canvas_, scene_.camera, lighting_, stage_, static_cast<int64_t>(view_.time), view_.blur}, to);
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
