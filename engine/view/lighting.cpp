#include "view/lighting.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/boughs.h"
#include "view/camera.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/stage.h"
#include "view/wind.h"
#include "world/world.h"

namespace beyond {

namespace {

// Names of lamps. The game's own in a room count from 0 to 47.
constexpr int kNamesOfRoom = 64, kRoomLight = 48, kDoorLight = 49, kPlayerLight = -1;
constexpr int kTorchLights = -3, kStageLights = -10;  // and below
// The round patch of light that the game draws for a lamp in a dark room, measured in the flat view: how many pixels it is from its middle to
// where it ends, for a lamp of the size 1, how bright its middle is, and how fast it gets darker.
constexpr double kPatch = 64, kPatchMiddle = 2.2, kPatchFalls = 2.5;

float highest(const Colour& colour) { return std::max({colour.red, colour.green, colour.blue}); }

// The moon stands low behind the trees, and every stroke of lightning comes from elsewhere. But one sees the light of all of them in the
// middle of the picture, in puddles and on wet leaves.
constexpr float kMoon[3] = {-0.50f, -0.38f, 0.778f};
constexpr float kStrokes[][3] = {{0.62f, -0.42f, 0.663f}, {-0.66f, -0.30f, 0.689f}, {0.18f, -0.62f, 0.764f}};
Lighting::Sun sun_from(const float (&from)[3]) {
    const float x = from[0] * 0.30f, y = -0.52f;
    return {{from[0], from[1], from[2]}, {x, y, std::sqrt(1 - x * x - y * y)}, -from[0] / from[2], -from[1] / from[2]};
}
constexpr int kCastle = 1;              // the first floor, right behind the night in the rain
constexpr int kVillage = 6;             // that of the village. The dwarves have their houses in the rock
constexpr float kBehindClouds = 0.20f;  // so much of the moon is left there
constexpr float kLightning = 4;         // how far the clouds are open for that: the whole sky is bright. The shaders know it by that number
constexpr int kTimeAround = 100000;     // the time that the shaders have begins anew after so many pictures

// Of the clouds that puddles show, with lightning in them.
constexpr float brightness_of(float open, float glow) { return 0.42f + 0.50f * open + 0.5f * glow; }

// How much of a length lies in the picture.
double shared(double from, double to, double start, double length) { return std::max(std::min(to, start + length) - std::max(from, start), 0.0); }
double seen(const RoomModel& model, double x, double y) {
    return shared(model.left, model.right, x, TiltedCamera::kWidth) * shared(model.top, model.bottom, y, TiltedCamera::kHeight);
}

}  // namespace

Lighting::Lighting(World& world, const RoomModels& rooms)
    : world_(world), rooms_(rooms), level_(world.memory.names.number("Level")), rooms_name_(world.memory.names.number("Rooms")),
      floor_(world.memory.names.number("Index")), dark_(world.memory.names.number("Lighting")),
      places_(world.memory.names.number("Lights_Pos")), colours_(world.memory.names.number("Lights_RGB")),
      last_(world.memory.names.number("Lights_LastIndex")), link_place_(world.memory.names.number("LinkLight_Pos")),
      link_colour_(world.memory.names.number("LinkLight_RGB")), game_light_(world.memory.names.number("GlobalLighting")),
      saves_(world.memory.names.number("SaveLevel")), has_boss_(world.memory.names.number("IsBossLevel")),
      boss_room_(world.memory.names.number("RoomIndex_Boss")), dies_(world.memory.names.number("LinkDead")),
      link_(find_object(world.game, "oLink")), intro_(find_object(world.game, "oIntro")), mood_(mood_of(1)), torches_(world, rooms) {}

const Value* Lighting::global(Name name) const { return world_.scripts.globals().find(name); }

void Lighting::clear() {
    shown_.clear();
    fresh_ = true;
}

void Lighting::update(double x, double y, int64_t time, const Stage& stage) {
    x_ = x;
    y_ = y;
    update_night(time);
    dimmed_ = (1 - 0.45f * stage.back) * stage.lamps;
    const auto gone = [&](const Room& room) {
        bool there = false;
        rooms_.each([&](const RoomModel& model) { there = there || model.index == room.index; });
        return !there;
    };
    shown_.erase(std::remove_if(shown_.begin(), shown_.end(), gone), shown_.end());
    const int floor = read_whole(read_member(global(level_), floor_), 1);
    if (floor != on_floor_) clear();  // the stairs lead to other rooms with the same numbers
    on_floor_ = floor;
    rooms_.each([&](const RoomModel& model) { update_room(model, floor, stage); });
    mix_moods(x, y);
    mood_.darker = both(mood_.darker, stage.tint);
    mood_.brighter = both(mood_.brighter, stage.tint);
    mood_.saturation *= stage.saturation;
    mood_.corners += stage.corners;

    lamps_.begin(fresh_);
    patches_.clear();
    rooms_.each([&](const RoomModel& model) {
        const Room& light = room(model.index);
        add_lamps(light, model.present, x, y, time, stage);
        add_room_light(light, model, x, y);
    });
    add_player_light(time);
    sort_patches();
    int torch = kTorchLights;
    for (const Torches::Torch& one : torches_.all()) {
        for (const Lamp& lamp : one.lamps()) add(torch--, lamp, 20);
    }
    for (const Guest& guest : guests) add(guest.name, guest.lamp, guest.weight);
    for (const Stage::Light& light : stage.lights) lamps_.add(kStageLights - light.name, light.lamp, 180);
    lamps_.choose();
    fresh_ = false;
}

void Lighting::set(const Mood& mood, float wet, const std::vector<Lamp>& lamps, int64_t time) {
    constexpr float kFewClouds = 1.2f;
    shown_.clear();
    rain_ = wet > 0;
    wet_ = wet;
    rooms_.each([&](const RoomModel& model) { shown_.push_back({model.index, 1, rain_, mood, false, {}, plain_tone()}); });
    mood_ = mood;
    sky_ = kFewClouds;
    clouds_ = brightness_of(Night::brightness(sky_), 0);
    time_ = static_cast<float>(time % kTimeAround);
    open_ = 1;
    walls_ = 0;
    lamps_.begin(true);
    patches_.clear();
    for (size_t i = 0; i < lamps.size(); i++) lamps_.add(static_cast<int>(i), lamps[i], static_cast<float>(lamps.size() - i));
    lamps_.choose();
}

// The rain falls as long as the game shows the night in front of the castle. In a stroke of lightning it switches its own light off.
void Lighting::update_night(int64_t time) {
    constexpr int kNextStroke = 1;  // the alarm of the game that counts down to it
    const Instance* const night = intro_ >= 0 ? world_.first(intro_) : nullptr;
    rain_ = night != nullptr;
    wet_ = rain_ ? 1.0f : 0.0f;
    time_ = static_cast<float>(time % kTimeAround);
    sun_ = kDay;
    torches_.update(rain_, time_);
    if (!night) {
        night_.clear();
        return;
    }
    // While the hero dies the game counts down again and again, and no stroke comes.
    const bool dies = read_number(global(dies_), 0) > 0.5;
    night_.update(dies ? -1 : night->alarm[kNextStroke], !dies && read_number(global(game_light_), 1) < 0.5);
    // As long as anything is left of a stroke the shadows are those of its light, and the moon comes back after that.
    const bool strikes = night_.flash() > 0;
    const float sky = Night::sky(time_);
    sky_ = strikes ? kLightning + night_.flash() : sky;
    sun_ = sun_from(strikes ? kStrokes[static_cast<size_t>(night_.strokes()) % std::size(kStrokes)] : kMoon);
    clouds_ = brightness_of(Night::brightness(sky), night_.glow());
}

float Lighting::moonlight(double x, double y) const {
    if (!rain_) return 1;
    return kBehindClouds + (1 - kBehindClouds) * Night::moon(static_cast<float>(x), static_cast<float>(y), time_, sky_);
}

float Lighting::shade_at(double x, double y, bool lower) const {
    constexpr float kIndoors = 0.6f;  // He is lit better than the floor, so that one never has to look for him.
    const float across = static_cast<float>(x), down = static_cast<float>(y), walls = static_cast<float>(rooms_.shade_at(x, y, lower, sun_.across, sun_.down));
    const Room& here = room_at(x, y);
    const float shade = here.walls ? kIndoors * (1 - light_through(here.openings, across, down)) : here.mood.leaves > 0 ? shade_of_crowns(across, down) : 0;
    return 1 - (1 - walls) * (1 - shade * here.open);
}

const Lighting::Room& Lighting::room(int index) const {
    const auto found = std::find_if(shown_.begin(), shown_.end(), [&](const Room& room) { return room.index == index; });
    return found == shown_.end() ? none_ : *found;
}

// --- Moods -----------------------------------------------------------------------------------------------------------

Mood Lighting::kind_of_mood(int room, int floor) const {
    if (read_number(global(saves_), 0) > 0.5) return mood_of_a_camp(floor);
    const Value* const level = global(level_);
    const bool boss = read_number(read_member(level, has_boss_), 0) > 0.5 && read_whole(read_member(level, boss_room_), -1) == room;
    return boss ? mood_of_a_boss(floor) : mood_of(floor);
}

void Lighting::update_room(const RoomModel& model, int floor, const Stage& stage) {
    const Value* const data = read_item(read_member(global(level_), rooms_name_), model.index);
    const float open = read_number(read_member(data, dark_), 0) > 0.5 ? 0.0f : 1.0f;
    auto found = std::find_if(shown_.begin(), shown_.end(), [&](const Room& room) { return room.index == model.index; });
    if (found == shown_.end()) {
        shown_.push_back({model.index, open, false, {}, false, {}, plain_tone()});
        found = shown_.end() - 1;
    }
    Room& room = *found;
    constexpr float kPace = 0.05f;
    room.open = std::clamp(open, room.open - kPace, room.open + kPace);
    room.rain = rain_ && !model.relief.indoors;
    Mood& mood = room.mood;
    mood = room.rain ? mood_of_the_rain() : model.is_house ? mood_of_a_house() : kind_of_mood(model.index, floor);
    room.tone = room.rain ? plain_tone() : model.is_house && floor == kVillage ? tone_of_a_house() : tone_of(floor);
    if (model.relief.indoors) {
        mood.leaves = mood.clouds = mood.wind = 0;
    } else {
        mood.panes = 0;
    }
    if (room.rain) {
        const Mood& stroke = mood_of_a_stroke();
        const float flash = night_.flash(), far = std::max(flash, 0.75f * night_.glow());
        mood.key = mood.key * night_.calm();
        const Mood dark = mood;
        mood = mix(dark, stroke, flash);
        mood.ambient = mood.ambient + Colour{0.10f, 0.13f, 0.20f} * (night_.glow() * (1 - flash));
        // The clouds and what lies far away have it longest.
        mood.haze = dark.haze * (1 - far) + stroke.haze * far;
        mood.haze_strength = dark.haze_strength + (stroke.haze_strength - dark.haze_strength) * far;
        mood.back = dark.back * (1 - far) + stroke.back * far;
        mood.exposure *= night_.eye();
    }
    if (floor == kCastle && model.relief.walls) {
        const float far = Night::far(time_);
        mood.key = mood.key * (1 + 0.45f * far);
        mood.haze = mood.haze * (1 + 0.40f * far);
        mood.beam_strength *= 1 + 0.9f * far;
    }
    // In the dark the game's own light counts. What this view adds would only make it grey.
    mood.panes *= room.open * (1 - stage.back);
    mood.beam_strength *= room.open * (1 - stage.back);
    mood.haze_strength *= 0.12f + 0.88f * room.open;
    mood.mist *= 0.2f + 0.8f * room.open;
    mood.polish *= 0.4f + 0.6f * room.open;
    mood.back = mood.back * (room.open * (1 - 0.7f * stage.back));
    mood.key = mood.key * (room.open * (1 - 0.55f * stage.back));
    const float lifted = 0.75f * (1 - room.open);
    mood.ambient = (mood.ambient * (0.35f + 0.65f * room.open) + Colour{lifted, lifted, lifted}) * (1 - 0.42f * stage.back);
    mood.back = both(mood.back, stage.light);
    mood.key = both(mood.key, stage.light);
    mood.ambient = both(mood.ambient, stage.light);
    mood.beams = both(mood.beams, stage.light);
    room.walls = model.relief.walls != nullptr;
    room.openings.clear();
    if (floor == kVillage && !model.relief.indoors) sun_ = kEvening;
    if (!room.walls) return;
    sun_ = kInside;
    const Rectangle all{static_cast<float>(model.left), static_cast<float>(model.top), static_cast<float>(model.right), static_cast<float>(model.bottom)};
    room.openings = openings_of(all, model.is_house ? Opening::kSquare : openings_on(floor), sun_.across, sun_.down, mood.pool, mood.panes);
}

// The air has the moods of all rooms in the picture, each as much as is seen of it. So nothing jumps while the camera moves over.
void Lighting::mix_moods(double x, double y) {
    double all = 0;
    rooms_.each([&](const RoomModel& model) {
        const double here = seen(model, x, y);
        if (here <= 0 && (all > 0 || shown_.size() > 1)) return;
        all += std::max(here, 1.0);
        const float part = static_cast<float>(std::max(here, 1.0) / all);
        const Room& light = room(model.index);
        mood_ = mix(mood_, light.mood, part);
        open_ += (light.open - open_) * part;
        walls_ += ((light.walls ? 1.0f : 0.0f) - walls_) * part;
    });
}

const Lighting::Room& Lighting::room_at(double x, double y) const {
    const RoomModel* nearest = nullptr;
    double least = 0;
    rooms_.each([&](const RoomModel& model) {
        const double away = std::max({model.left - x, x - model.right, 0.0}) + std::max({model.top - y, y - model.bottom, 0.0});
        if (nearest && away >= least) return;
        nearest = &model;
        least = away;
    });
    return nearest ? room(nearest->index) : none_;
}

// --- Lamps -----------------------------------------------------------------------------------------------------------

// `present` is how much of its room is there.
void Lighting::add(int name, Lamp lamp, float weight, float present) {
    // Of one that is further away nothing arrives in the picture.
    constexpr double kCorner = 200;
    if (std::hypot(lamp.x - x_ - TiltedCamera::kWidth / 2, lamp.y - y_ - TiltedCamera::kHeight / 2) > kCorner + lamp.reach) return;
    lamp.casts = lamp.sum() >= 0.8f;
    lamp.colour = lamp.colour * (dimmed_ * present);
    lamp.halo *= present;
    lamps_.add(name, lamp, weight);
}

// Where a lamp is that the flat picture has at a place: a little over the floor, or in front of the wall that shows it.
void Lighting::hang(double x, double y, Lamp& lamp) const {
    constexpr double kAside = 5, kBefore = 6, kHighest = 24, kOverFloor = 15, kOverPlace = 6;
    const double floor = floor_at(x, y);
    Walls::Place at{x, y, floor};
    if (rooms_.find_place(x, y, floor < 0, at)) {
        if (at.x != x) at.x += at.x > x ? kAside : -kAside;
        if (at.y > y) at.y += kBefore;
    }
    lamp.x = static_cast<float>(at.x);
    lamp.y = static_cast<float>(at.y);
    lamp.z = static_cast<float>(std::min(at.z, floor + kHighest) + (at.z > floor ? kOverPlace : kOverFloor));
    Spot spot;
    lamp.on_scenery = rooms_.find_spot(x, y, rooms_.is_low(x, y), spot);
}

// The one that the walls of a room stand on.
float Lighting::floor_at(double x, double y) const {
    const RoomModel* const room = rooms_.room_at(x, y);
    return room && room->relief.tall ? kLowerFloor : 0;
}

void Lighting::add_lamps(const Room& room, float present, double x, double y, int64_t time, const Stage& stage) {
    const Value* const data = read_item(read_member(global(level_), rooms_name_), room.index);
    const Value *const places = read_member(data, places_), *const colours = read_member(data, colours_);
    const int last = read_whole(read_member(data, last_), -1);
    const Instance* const link = world_.first(link_);
    for (int i = 0; i <= last; i++) {
        const auto place = [&](int number) { return read_number(read_item(places, i * 3 + number), 0); };
        const auto tone = [&](int number) { return static_cast<float>(read_number(read_item(colours, i * 3 + number), 0)); };
        const double radius = place(2);
        const Colour given{tone(0), tone(1), tone(2)};
        const float top = highest(given), low = std::min({given.red, given.green, given.blue});
        if (top < 0.02f || radius < 0.02) continue;
        if (room.open < 1) patches_.push_back({place(0), place(1), kPatch * radius, kPatchMiddle * top});
        const double across = place(0) - x - TiltedCamera::kWidth / 2, down = place(1) - y - TiltedCamera::kHeight / 2;
        const double far = across * across + down * down;
        Lamp lamp;
        hang(place(0), place(1), lamp);
        lamp.reach = static_cast<float>(std::clamp(48 * radius + 22, 22.0, 150.0));
        const bool white = top - low < 0.12f;
        if (white && radius > 1.2) {
            // Torches are white in the game. In a lit room they make warm islands, and around them everything keeps the colour of its area.
            const double beat = static_cast<double>(time), flicker = 1 + 0.05 * std::sin(beat * 0.23 + i * 2.1) + 0.04 * std::sin(beat * 0.41 + i * 4.7);
            lamp.colour = Colour{1, 0.62f, 0.28f} * (top * (2.5f + 0.7f * room.open) * static_cast<float>(flicker));
            lamp.halo = 0.42f;
            lamp.reach *= 1 - 0.26f * room.open;
            // They can go out while something happens.
            const float burns = stage.fire_at(lamp.x, lamp.y);
            if (burns <= 0) continue;
            lamp.colour = lamp.colour * burns;
            lamp.halo *= burns;
        } else {
            // In the dark the flat pictures have this colour already. Twice would be too much of it.
            // In a lit one it is light from outside, which is no paint.
            const float own = 0.2f + 0.4f * room.open, grey = (1 - own) * top;
            lamp.colour = (given * own + Colour{grey, grey, grey}) * 1.5f;
            lamp.halo = white ? 0.10f : 0.30f;
        }
        // Link shall not stand in a mist of light.
        if (link) lamp.halo *= static_cast<float>(std::clamp<double>(std::hypot(lamp.x - link->x, lamp.y - link->y) / 48, 0.25, 1));
        lamp.flame = lamp.reach >= 70 && lamp.colour.red >= lamp.colour.blue * 2;
        lamp.fixed = true;
        add(room.index * kNamesOfRoom + i, lamp, static_cast<float>(top * radius / (1 + far / 9000)), present);
    }
}

// A lit room has some light of its own in its middle, and a house daylight at its door, as much as the picture shows of the room.
void Lighting::add_room_light(const Room& room, const RoomModel& model, double x, double y) {
    if (room.rain || !model.relief.indoors || room.open <= 0) return;
    const double width = model.right - model.left, height = model.bottom - model.top;
    const double whole = std::min(width, TiltedCamera::kWidth) * std::min(height, TiltedCamera::kHeight);
    const float part = static_cast<float>(std::min(1.6 * seen(model, x, y) / whole, 1.0)) * room.open;
    if (part < 0.02f) return;
    Lamp lamp;
    lamp.x = static_cast<float>(model.left + width / 2);
    lamp.y = static_cast<float>(model.top + height / 2 + 8);
    const float floor = model.relief.tall ? kLowerFloor : 0;
    lamp.z = floor + 74;
    lamp.reach = static_cast<float>(std::clamp(std::max(width, height) * 0.75, 120.0, 260.0));
    lamp.colour = room.mood.room * part;
    add(room.index * kNamesOfRoom + kRoomLight, lamp, 0.01f + part, model.present);
    if (!model.is_house || !model.has_door) return;
    lamp.x = static_cast<float>(model.door_x);
    lamp.y = static_cast<float>(model.door_y + 2);
    lamp.z = floor + 22;
    lamp.reach = 96;
    lamp.colour = Colour{1.5f, 1.42f, 1.22f} * part;
    lamp.halo = 0.34f;
    lamp.fixed = true;
    add(room.index * kNamesOfRoom + kDoorLight, lamp, 5, model.present);
}

// In the dark Link has the lamp that the game gives him, and in the rain a little light that only this view knows.
void Lighting::add_player_light(int64_t time) {
    Instance* const link = world_.first(link_);
    if (!link) return;
    const Room& here = room_at(link->x, link->y);
    Lamp lamp;
    if (here.rain) {
        // He holds it before him. A gust makes its flame small and restless.
        const float blow = Wind::gust(static_cast<float>(link->x), static_cast<float>(link->y), time_);
        const double beat = static_cast<double>(time);
        const float restless = static_cast<float>(0.6 * std::sin(beat * 0.37) + 0.4 * std::sin(beat * 0.83 + 1)) * (0.03f + 0.13f * blow);
        lamp.x = static_cast<float>(link->x) - 2 * blow;
        lamp.y = static_cast<float>(link->y + 5);
        lamp.z = 17;
        lamp.reach = 98;
        lamp.colour = here.mood.room * (1 - 0.22f * blow + restless);
        lamp.halo = 0.16f;
    } else {
        const Value* const place = global(link_place_);
        const float top = static_cast<float>(read_number(read_item(global(link_colour_), 0), 0)) * (1 - here.open);
        if (top < 0.02f) return;
        const double radius = read_number(read_item(place, 2), 0);
        lamp.x = static_cast<float>(read_number(read_item(place, 0), 0));
        lamp.y = static_cast<float>(read_number(read_item(place, 1), 0));
        lamp.z = floor_at(link->x, link->y) + 18;
        lamp.reach = static_cast<float>(std::clamp(50 * radius, 20.0, 130.0));
        if (radius > 0) patches_.push_back({lamp.x, lamp.y, kPatch * radius, kPatchMiddle * top});
        lamp.colour = Colour{1.6f, 1.05f, 0.5f} * top;
        lamp.halo = 0.2f;
    }
    add(kPlayerLight, lamp, 100);
}

void Lighting::sort_patches() {
    const auto outside = [&](const Patch& patch) {
        const double across = std::max({x_ - patch.x, patch.x - x_ - TiltedCamera::kWidth, 0.0}), down = std::max({y_ - patch.y, patch.y - y_ - TiltedCamera::kHeight, 0.0});
        return std::hypot(across, down) - patch.reach;
    };
    std::stable_sort(patches_.begin(), patches_.end(), [&](const Patch& one, const Patch& other) { return outside(one) < outside(other); });
}

double Lighting::Patch::light(double at_x, double at_y) const { return bright * std::pow(std::max(1 - std::hypot(x - at_x, y - at_y) / reach, 0.0), kPatchFalls); }

// The lamps above are stronger and end sooner than the game's light, so they cannot tell. body_shaders.h works out the same.
float Lighting::shown_at(double x, double y) const {
    const float open = room_at(x, y).open;
    double lit = 0;
    for (const Patch& patch : patches_) lit += patch.light(x, y);
    return open + (1 - open) * static_cast<float>(std::min(lit, 1.0));
}

// Everything is also lit a little by itself, so that nobody gets lost in the dark.
Colour Lighting::away_from_lamps(double x, double y) const {
    const Mood& mood = room_at(x, y).mood;
    return (mood.ambient * 0.9f + mood.key * (0.62f * moonlight(x, y)) + Colour{0.08f, 0.08f, 0.08f}) * mood.exposure;
}

}  // namespace beyond
