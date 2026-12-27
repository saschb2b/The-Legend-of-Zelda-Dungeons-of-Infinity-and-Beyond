#include "view/lighting.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/boughs.h"
#include "view/camera.h"
#include "view/dark_rooms.h"
#include "view/hall.h"
#include "view/passed.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/stage.h"
#include "view/wind.h"
#include "view/window_light.h"
#include "world/world.h"

namespace beyond {

namespace {

// Names of lamps. The game's own in a room count from 0 to 47.
constexpr int kNamesOfRoom = 80, kRoomLight = 48, kDoorLight = 49, kWindowLights = 50, kFireLights = 54, kPlayerLight = -1, kPassing = -2;
constexpr int kTorchLights = -3, kStageLights = -10;  // and below
// The round patch of light that the game draws for a lamp in a dark room, measured in the flat view: how many pixels it is from its middle to
// where it ends, for a lamp of the size 1, how bright its middle is, and how fast it gets darker.
constexpr double kPatch = 64, kPatchMiddle = 2.2, kPatchFalls = 2.5;
constexpr float kLeastLight = 0.0185f;  // of each of them, however far away it is
constexpr double kHighest = 24, kOverPlace = 6;  // A lamp hangs no higher over the floor than that before a wall, and so much over its place there

float highest(const Colour& colour) { return std::max({colour.red, colour.green, colour.blue}); }

// The moon stands low behind the trees, and every stroke of lightning comes from elsewhere. But one sees the light of all of them in the
// middle of the picture, in puddles and on wet leaves.
constexpr float kMoon[3] = {-0.50f, -0.38f, 0.778f};
constexpr float kStrokes[][3] = {{0.62f, -0.42f, 0.663f}, {-0.66f, -0.30f, 0.689f}, {0.18f, -0.62f, 0.764f}};
Lighting::Sun sun_from(const float (&from)[3]) {
    const float x = from[0] * 0.30f, y = -0.52f;
    return {{from[0], from[1], from[2]}, {x, y, std::sqrt(1 - x * x - y * y)}, {-from[0] / from[2], -from[1] / from[2], 0.04f}, 0};
}
// Who sees the sky sees where they are: low over the towers in the north. What is wet shines all the way from there to the eye.
Lighting::Sun sun_behind(float aside) {
    const float x = 0.30f * aside, y = -0.82f, z = std::sqrt(1 - x * x - y * y), shine_x = 0.15f * aside, shine_y = -0.93f;
    return {{x, y, z}, {shine_x, shine_y, std::sqrt(1 - shine_x * shine_x - shine_y * shine_y)}, {-x / z, -y / z, 0.04f}, 0};
}
constexpr float kMoonAside = -0.6f;
Lighting::Sun mix(const Lighting::Sun& a, const Lighting::Sun& b, float part) {
    if (part >= 1) return b;
    const auto between = [part](float from, float to) { return from + (to - from) * part; };
    Lighting::Sun mixed{{}, {}, {between(a.fall.across, b.fall.across), between(a.fall.down, b.fall.down), between(a.fall.soft, b.fall.soft)}, between(a.back, b.back)};
    const auto turn = [part](const float (&from)[3], const float (&to)[3], float (&way)[3]) {
        for (int i = 0; i < 3; i++) way[i] = from[i] + (to[i] - from[i]) * part;
        const float length = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        for (float& one : way) one /= length;
    };
    turn(a.from, b.from, mixed.from);
    turn(a.shine, b.shine, mixed.shine);
    return mixed;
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

// A lamp burns as its fire does, with so much of its changes.
void shine(Lamp& lamp, float left) {
    lamp.burns = 1 + left * (lamp.burns - 1);
    lamp.colour = Burning::Moment{lamp.burns}.of(lamp.colour);
    lamp.halo *= lamp.burns;
}

}  // namespace

Lighting::Sun Lighting::moon(bool is_behind) { return is_behind ? sun_behind(kMoonAside) : sun_from(kMoon); }
Lighting::Sun Lighting::next_stroke() const { return sun_behind(night_.next_aside()); }
Lighting::Sun Lighting::sun_on(int floor, bool night) { return night ? sun_from(kMoon) : floor == kVillage ? kEvening : floor < kCastle ? kDay : kInside; }

Lighting::Lighting(World& world, const RoomModels& rooms, const Draughts* draughts)
    : world_(world), rooms_(rooms), level_(world.memory.names.number("Level")), rooms_name_(world.memory.names.number("Rooms")),
      floor_(world.memory.names.number("Index")), dark_(world.memory.names.number("Lighting")),
      places_(world.memory.names.number("Lights_Pos")), colours_(world.memory.names.number("Lights_RGB")),
      last_(world.memory.names.number("Lights_LastIndex")), link_place_(world.memory.names.number("LinkLight_Pos")),
      link_colour_(world.memory.names.number("LinkLight_RGB")), lantern_place_(world.memory.names.number("LanternPlace")), game_light_(world.memory.names.number("GlobalLighting")),
      saves_(world.memory.names.number("SaveLevel")), has_boss_(world.memory.names.number("IsBossLevel")),
      boss_room_(world.memory.names.number("RoomIndex_Boss")), dies_(world.memory.names.number("LinkDead")), arcade_(world.memory.names.number("NovaArcade")), hung_(world.memory.names.number("NovaArcadeLamps")),
      new_year_(world.memory.names.number("NovaFireworks")), midnight_(world.memory.names.number("NovaMidnight")),
      room_index_(world.memory.names.number("RoomIndex")), light_index_(world.memory.names.number("LightIndex")),
      link_(find_object(world.game, "oLink")), intro_(find_object(world.game, "oIntro")), bowl_(find_object(world.game, "oTorch")), draughts_(draughts), mood_(mood_of(1)), torches_(world, rooms) {}

const Value* Lighting::global(Name name) const { return rooms_.level().global(name); }

void Lighting::clear() {
    shown_.clear();
    burning_.clear();
    fresh_ = true;
}

void Lighting::update(double x, double y, int64_t time, const Stage& stage, int passed) {
    x_ = x;
    y_ = y;
    update_night(time, passed);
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
    follow_storm(floor, passed);
    rooms_.each([&](const RoomModel& model) { update_room(model, floor, stage, passed); });
    mix_moods(x, y);
    mood_.darker = both(mood_.darker, stage.tint);
    mood_.brighter = both(mood_.brighter, stage.tint);
    mood_.saturation *= stage.saturation;
    mood_.corners += stage.corners;

    lamps_.begin(fresh_, passed);
    light_bowls();
    patches_.clear();
    everywhere_ = {};
    double dark = 0;  // how much of the picture is in dark rooms
    rooms_.each([&](const RoomModel& model) {
        const Room& light = room(model.index);
        if (light.open < 1) dark += seen(model, x, y);
        add_patches(light, model, x, y, stage);
        each_lamp(light, model, x, y, stage, &burning_, [&](int name, const Lamp& lamp, float weight, float present) {
            if (lamp.own >= 0) fires_.push_back({name, lamp, weight, present});
            else add(name, lamp, weight, present);
        });
    });
    light_fires();
    // On the way from one of them to another it is that of both, each as much as one sees of it.
    if (dark > 0) everywhere_ = everywhere_ * (1 / static_cast<float>(dark));
    add_player_light(passed);
    add_fireworks();
    sort_patches();
    int torch = kTorchLights;
    for (const Torches::Torch& one : torches_.all()) {
        for (const Lamp& lamp : one.lamps()) add(torch--, lamp, 20);
    }
    push_flames();
    let_go_by(floor, passed);
    for (const Guest& guest : guests) add(guest.name, guest.lamp, guest.weight);
    for (const Stage::Light& light : stage.lights) {
        Lamp lamp = light.lamp;
        if (lamp.own >= 0) {
            burn(burning_, lamp, Burning::kHearth, lamp.own, 1);
            shine(lamp, Burning::left_of(lamp.burns - 1));
        }
        lamps_.add(kStageLights - light.name, lamp, 180);
    }
    lamps_.choose();
    constexpr float kEyes = 0.03f;
    used_to_ = fresh_ ? open_ : used_to_ + (open_ - used_to_) * eased(kEyes, passed);
    fresh_ = false;
}

void Lighting::set(const Mood& mood, float wet, const std::vector<Lamp>& lamps, int64_t time, float burns) {
    constexpr float kFewClouds = 1.2f;
    shown_.clear();
    rain_ = wet > 0;
    wet_ = wet;
    rooms_.each([&](const RoomModel& model) { shown_.push_back({model.index, 1, rain_, mood, false, {}, plain_tone()}); });
    mood_ = mood;
    sky_ = kFewClouds;
    clouds_ = brightness_of(Night::brightness(sky_), 0);
    time_ = static_cast<float>(time % kTimeAround);
    open_ = used_to_ = 1;
    walls_ = 0;
    player_burns_ = lantern_ = burns;
    lamps_.begin(true);
    patches_.clear();
    everywhere_ = {};
    for (size_t i = 0; i < lamps.size(); i++) lamps_.add(static_cast<int>(i), lamps[i], static_cast<float>(lamps.size() - i));
    lamps_.choose();
}

// The rain falls as long as the game shows the night in front of the castle. In a stroke of lightning it switches its own light off.
void Lighting::update_night(int64_t time, int passed) {
    constexpr int kNextStroke = 1;  // the alarm of the game that counts down to it
    const Instance* const night = rooms_.level().first(intro_);
    rain_ = night != nullptr;
    wet_ = rain_ ? 1.0f : 0.0f;
    time_ = static_cast<float>(time % kTimeAround);
    sun_ = kDay;
    burning_.begin(time_, passed);
    torches_.update(rain_, time_, burning_);
    fireworks_.update({time, since_new_year()}, has_fireworks());
    place_fireworks();
    if (!night) {
        night_.clear();
        return;
    }
    // While the hero dies the game counts down again and again, and no stroke comes.
    const bool dies = read_number(global(dies_), 0) > 0.5;
    night_.update(dies ? -1 : night->alarm[kNextStroke], !dies && read_number(global(game_light_), 1) < 0.5, passed);
    // As long as anything is left of a stroke the shadows are those of its light, and the moon comes back after that.
    const bool strikes = night_.flash() > 0;
    const float sky = Night::sky(time_);
    sky_ = strikes ? kLightning + night_.flash() : sky;
    sun_ = sun_from(strikes ? kStrokes[static_cast<size_t>(night_.strokes()) % std::size(kStrokes)] : kMoon);
    if (low_ > 0) sun_ = mix(sun_, sun_behind(strikes ? night_.aside() : kMoonAside), low_);
    clouds_ = brightness_of(Night::brightness(sky), night_.glow());
}

// The storm goes on behind the walls of a hall. One sees its lightning best where tall windows let it in.
void Lighting::follow_storm(int floor, int passed) {
    constexpr int kSecond = 60;
    constexpr Rare::Kind kLightningFarAway{Night::kFarLasts, 18 * kSecond, 16 * kSecond};
    const int here = rooms_.level().here();
    Rare::Place place = Rare::kNowhere;
    rooms_.each([&](const RoomModel& model) {
        if (model.index != here || !model.hall || model.hall->flash <= 0 || is_dark(here)) return;
        place = light_through(model.windows).flares > 0 ? Rare::kBest : Rare::kAnywhere;
    });
    storm_.update(kLightningFarAway, floor, here, place, passed);
    far_flash_ = Night::far(storm_.age()) * storm_.shown();
}

bool Lighting::rains() const { return rooms_.level().first(intro_) != nullptr; }
bool Lighting::snows() const { return rooms_.level().snows(); }
bool Lighting::is_last_evening() const { return rooms_.level().is_last_evening(); }

bool Lighting::is_dark(int index) const { return rooms_.level().is_dark(index); }

float Lighting::moonlight(double x, double y) const {
    if (!rain_) return 1;
    return kBehindClouds + (1 - kBehindClouds) * Night::moon(static_cast<float>(x), static_cast<float>(y), time_, sky_);
}

float Lighting::shade_at(double x, double y, bool lower) const {
    const Room& here = room_at(x, y);
    // The light from a window has its way free (windows.h).
    const float walls = here.sunlight.has_sun() ? 0 : static_cast<float>(rooms_.shade_at(x, y, lower, sun_.fall.across, sun_.fall.down));
    const float crowns = !here.walls && here.mood.leaves > 0 ? shade_of_crowns(static_cast<float>(x), static_cast<float>(y)) : 0;
    return 1 - (1 - walls) * (1 - crowns * here.open);
}

float Lighting::shade_of_figure(double x, double y, bool lower, float kept) const {
    constexpr float kIndoors = 0.6f, kInSun = 0.8f, kChest = 7;  // He is lit better than the floor, so that one never has to look for him.
    const Room& here = room_at(x, y);
    if (!here.walls) return kept;
    const float across = static_cast<float>(x), down = static_cast<float>(y), floor = lower ? static_cast<float>(kLowerFloor) : 0;
    const float broad = kIndoors * here.open * (1 - here.sunlight.broad(across, down));
    return 1 - (1 - kept) * (1 - broad) - kInSun * here.open * here.sunlight.through(across, down, floor + kChest);
}

Colour Lighting::behind_figure(double x, double y, double z) const {
    constexpr float kShoulders = 14;
    const Room& here = room_at(x, y);
    const float lies = light_through(here.sunlight.style).on_edges;
    if (lies <= 0 || !here.sunlight.has_sun()) return {};
    return here.sun * (lies * here.sunlight.through(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) + kShoulders));
}

const Lighting::Room& Lighting::room(int index) const {
    const auto found = std::find_if(shown_.begin(), shown_.end(), [&](const Room& room) { return room.index == index; });
    return found == shown_.end() ? none_ : *found;
}

// --- Moods -----------------------------------------------------------------------------------------------------------

Mood Lighting::kind_of_mood(int room, int floor) const {
    if (read_number(global(saves_), 0) > 0.5) return mood_of_a_camp(floor);
    return is_lair(room) ? mood_of_a_boss(floor) : mood_of(floor);
}

bool Lighting::is_lair(int room) const {
    const Value* const level = global(level_);
    return read_number(read_member(level, has_boss_), 0) > 0.5 && read_whole(read_member(level, boss_room_), -1) == room;
}

// Its light is one of the room if it falls in there. What rises over the walls has it in any case (Standing::draw_storeys).
void Lighting::let_go_by(int floor, int passed) {
    constexpr float kWeight = 30;
    static constexpr StoreyMoment::Habit kNone;
    const RoomModel* const here = rooms_.current();
    const bool is_hall = here && here->hall && here->storey.quads > 0;
    const StoreyMoment::Habit& habit = is_hall ? here->hall->moment : kNone;
    const int index = rooms_.level().here();
    moment_.update({floor, index, is_dark(index), rooms_.level().is_calm() && !is_lair(index)}, is_hall ? &here->storey : nullptr, habit, passed);
    if (moment_.where() >= 0 && moment_.enters()) add(kPassing, moment_.lamp(), kWeight);
}

void Lighting::update_room(const RoomModel& model, int floor, const Stage& stage, int passed) {
    const float open = is_dark(model.index) ? 0.0f : 1.0f;
    auto found = std::find_if(shown_.begin(), shown_.end(), [&](const Room& room) { return room.index == model.index; });
    if (found == shown_.end()) {
        shown_.push_back({model.index, open, false, {}, false, {}, plain_tone()});
        found = shown_.end() - 1;
    }
    Room& room = *found;
    const float pace = 0.05f * static_cast<float>(passed);
    room.open = std::clamp(open, room.open - pace, room.open + pace);
    find_light(room, model, floor, stage);
}

Lighting::Room Lighting::light_in(const RoomModel& model) const {
    Room room{model.index, is_dark(model.index) ? 0.0f : 1.0f, false, {}, false, {}, plain_tone()};
    find_light(room, model, model.floor, Stage{});
    return room;
}

// All of it, once it is known how far the room is open.
void Lighting::find_light(Room& room, const RoomModel& model, int floor, const Stage& stage) const {
    const Value* const data = read_item(read_member(global(level_), rooms_name_), model.index);
    room.dark = is_dark(model.index);
    room.rain = rain_ && !model.relief.indoors;
    room.snows = model.snows;
    Mood& mood = room.mood;
    room.is_arcade = read_number(read_member(data, arcade_), 0) > 0.5;
    mood = room.rain ? mood_of_the_rain() : room.is_arcade ? mood_of_the_arcade() : model.is_house ? mood_of_a_house() : model.evening ? mood_of_the_last_evening() : room.snows ? mood_of_the_winter() : kind_of_mood(model.index, floor);
    room.tone = room.rain ? plain_tone() : room.is_arcade ? tone_of_the_arcade() : model.is_house && floor == kVillage ? tone_of_a_house() : room.snows ? tone_of_the_winter() : tone_of(floor);
    if (model.is_house && !room.is_arcade && is_last_evening()) mood = mood_of_a_house_in_the_evening();
    if (model.relief.indoors) {
        mood.leaves = mood.clouds = mood.wind = 0;
    } else {
        mood.panes = 0;
    }
    if (room.rain) {
        const Mood stroke = low_ > 0 ? mix(mood_of_a_stroke(), mood_of_a_far_stroke(), low_) : mood_of_a_stroke();
        const float flash = night_.flash(), far = std::max(flash, 0.75f * night_.glow());
        // On the way from the title into the game the moon goes to its other place while a cloud hides it.
        const float turns = 4 * low_ * (1 - low_);
        mood.key = mood.key * (night_.calm() * (1 - 0.85f * turns * turns));
        const Mood dark = mood;
        mood = mix(dark, stroke, flash);
        mood.ambient = mood.ambient + Colour{0.10f, 0.13f, 0.20f} * (night_.glow() * (1 - flash));
        // The clouds and what lies far away have it longest.
        mood.haze = dark.haze * (1 - far) + stroke.haze * far;
        mood.haze_strength = dark.haze_strength + (stroke.haze_strength - dark.haze_strength) * far;
        mood.back = dark.back * (1 - far) + stroke.back * far;
        mood.exposure *= night_.eye();
        light_up(mood);
    }
    if (is_outdoors(model)) light_up(mood);
    // Lightning in the clouds far away. Where tall windows let the storm in it is only in their light, and nothing else of the room flickers.
    const WindowLight& falls = light_through(model.windows);
    // Most of it is seen on the floor: the panes and the air before them are bright already, and would only turn white.
    const float flares = falls.flares * far_flash_, on_glass = 1 + 0.5f * flares, in_air = 1 + 0.28f * flares;
    const float far_away = model.hall && falls.flares <= 0 ? model.hall->flash * far_flash_ : 0;
    mood.key = mood.key * (1 + 0.45f * far_away);
    mood.haze = mood.haze * (1 + 0.40f * far_away);
    mood.beam_strength *= 1 + 0.9f * far_away;
    if (model.hall) mood = model.hall->in(mood);
    // Whoever comes from the light finds a dark room darker at first, and whoever comes out of that is dazzled.
    mood.exposure *= 1 + 0.35f * (open_ - used_to_);
    // In the dark the game's own light counts. What this view adds would only make it grey.
    const bool has_windows = mood.panes > 0;
    mood.panes *= room.open * (1 - stage.back);
    mood.beam_strength *= room.open * (1 - stage.back) * in_air;
    mood.pool *= falls.pool;
    mood.haze_strength *= 0.30f + 0.70f * room.open;
    mood.corners *= 0.60f + 0.40f * room.open;
    mood.mist *= 0.2f + 0.8f * room.open;
    mood.polish *= 0.4f + 0.6f * room.open;
    mood.back = mood.back * ((0.80f + 0.20f * room.open) * (1 - 0.7f * stage.back));
    mood.key = mood.key * (room.open * (1 - 0.55f * stage.back));
    mood.ambient = (mood.ambient * (room.open * falls.around) + in_a_dark_room(mood.ambient) * (1 - room.open)) * (1 - 0.42f * stage.back);
    mood.back = both(mood.back, stage.light);
    mood.key = both(mood.key, stage.light);
    mood.ambient = both(mood.ambient, stage.light);
    mood.beams = both(mood.beams, stage.light);
    room.walls = model.relief.walls != nullptr;
    room.closed = room.walls && !room.rain && !sky_over(model);
    room.sunlight = {};
    room.main = sun_of(model, room);
    room.takes = 0.94f;
    room.shady = 0;
    if (!room.walls) return find_shade(room);
    if (model.relief.meadow) {
        // Cliffs are walls under the open sky: there the sun is as bright at the edges of the room as in its middle.
        constexpr float kLateSun = 0.52f;
        mood.key = mood.key * kLateSun;
        return find_shade(room);
    }
    const Rectangle all{static_cast<float>(model.left), static_cast<float>(model.top), static_cast<float>(model.right), static_cast<float>(model.bottom)};
    // Where others have windows a room without any has more of the light from no side.
    const float pool = has_windows && model.windows.all.empty() ? 0.5f + 0.5f * mood.pool : mood.pool;
    room.sunlight = sunlight_of(model.windows, all, pool, static_cast<float>(x_ + TiltedCamera::kWidth / 2), static_cast<float>(y_ + TiltedCamera::kHeight / 2));
    if (mood.panes <= 0) room.sunlight.count = 0;
    room.sun = both(both(mood.key, mood.sun), falls.hue) * (mood.panes * falls.strong * (1 + flares));
    room.glass = has_windows ? (0.10f + 0.90f * room.open) * (on_glass + 0.8f * far_away) : 0;
    find_shade(room);
}

// How much light its shade takes, so that it looks as dark as it has to.
void Lighting::find_shade(Room& room) const {
    constexpr float kMost = 0.65f, kInShadow = 0.62f;  // of the light from everywhere, and of the main light where another one throws the shadow
    constexpr float kLimit = 0.72f;                    // as in kLight, which keeps much light from turning everything white
    const auto seen = [](float light) { return light / (1 + kLimit * std::max(light - 1, 0.0f)); };
    room.darker = 0.38f;
    if (room.rain) return;  // the storm has its own
    const float at_most = room.sunlight.has_sun() && room.sunlight.down > 0 ? kInShadow : room.takes;
    const auto bright = [](const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; };
    const float around = bright(room.mood.ambient), main = bright(room.mood.key) * room.main.from[2], most = highest(room.mood.ambient + room.mood.key * room.main.from[2]);
    if (around <= 0) return;
    const float looks = (room.walls ? kShadeInside : kShade) * seen(most), left = (looks <= 1 ? looks : looks * (1 - kLimit) / (1 - kLimit * looks)) / most;
    // First of the main light, and if that is not enough, of the other one.
    room.takes = main > 0 ? std::clamp(1 - (left * (around + main) - around) / main, 0.0f, at_most) : at_most;
    const float gone = std::clamp(1 - (left * (around + main) - main * (1 - room.takes)) / around, 0.0f, kMost) * room.open;
    room.shady = room.takes > 0 ? gone / room.takes : 0;
    room.darker = 1 - seen(most * (1 - (gone * around + room.takes * main) / (around + main))) / seen(most);
}

// How the main light falls in a room.
Lighting::Sun Lighting::sun_of(const RoomModel& model, const Room& light) const {
    if (light.rain) return sun_;
    if (const Sun* const sky = sky_over(model)) return *sky;
    Sun sun = kInside;
    sun.fall = fall_in(model, light.dark);
    return sun;
}

// The village lies as low as the lower floors, and cliffs go up from it.
bool Lighting::is_outdoors(const RoomModel& model) { return model.floor == kVillage && !model.relief.indoors; }

// The light in the open, or null between walls. The way between the stars has a light as low as the village.
const Lighting::Sun* Lighting::sky_over(const RoomModel& model) {
    if (is_outdoors(model)) return model.evening ? &kDusk : model.snows ? &kWinter : &kEvening;
    if (model.heights.enclosed) return nullptr;
    return model.relief.walls ? &kEvening : &kDay;
}

Slant Lighting::fall_in(const RoomModel& model, bool dark) {
    constexpr float kLongest = 0.42f, kSoft = 0.07f;  // a window is wide
    if (const Sun* const sky = sky_over(model)) return sky->fall;
    const RoomWindows& windows = model.windows;
    const bool has_sun = !dark && windows.down > 0 && std::any_of(windows.all.begin(), windows.all.end(), [](const RoomWindow& one) { return one.sunny; });
    if (!has_sun) return kInside.fall;
    const float shorter = std::min(kLongest / std::hypot(windows.across, windows.down), 1.0f);
    return {windows.across * shorter, windows.down * shorter, kSoft};
}

// The air has the moods of all rooms in the picture, each as much as is seen of it, and shadows fall as there. So nothing jumps while the camera moves
// over.
void Lighting::mix_moods(double x, double y) {
    double all = 0;
    Sun sun = sun_;
    rooms_.each([&](const RoomModel& model) {
        const double here = seen(model, x, y);
        if (here <= 0 && (all > 0 || shown_.size() > 1)) return;
        all += std::max(here, 1.0);
        const float part = static_cast<float>(std::max(here, 1.0) / all);
        const Room& light = room(model.index);
        mood_ = mix(mood_, light.mood, part);
        open_ += (light.open - open_) * part;
        walls_ += ((light.walls ? 1.0f : 0.0f) - walls_) * part;
        sun = mix(sun, sun_of(model, light), part);
    });
    sun_ = sun;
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
    // Of one that is further away nothing arrives in the picture, but walls there may give something back (returned_light.h). A kept floor is shown as a whole.
    constexpr double kCorner = 200;
    if (!rooms_.level().is_kept() && std::hypot(lamp.x - x_ - TiltedCamera::kWidth / 2, lamp.y - y_ - TiltedCamera::kHeight / 2) > kCorner + lamp.reach) weight = 0;
    lamp.casts = lamp.sum() >= 0.8f && weight > 1;
    lamp.colour = lamp.colour * (dimmed_ * present);
    lamp.halo *= present;
    if (lamp.flame && lamp.own < 0) lamp.sway(time_);
    lamp.worn = name == kPlayerLight;
    lamps_.add(name, lamp, weight);
}

// Where a lamp is that the flat picture has at a place: a little over the floor, or in front of the wall that shows it.
bool Lighting::hang(double x, double y, Lamp& lamp) const {
    constexpr double kAside = 5, kBefore = 6, kOverFloor = 15;
    const double floor = floor_at(x, y);
    Walls::Place at{x, y, floor};
    const bool is_wall = rooms_.find_place(x, y, floor < 0, at);
    if (is_wall) {
        lamp.pair = at.x == x;
        if (at.x != x) at.x += at.x > x ? kAside : -kAside;
        if (at.y > y) at.y += kBefore;
    }
    lamp.x = static_cast<float>(at.x);
    lamp.y = static_cast<float>(at.y);
    lamp.z = static_cast<float>(std::min(at.z, floor + kHighest) + (at.z > floor ? kOverPlace : kOverFloor));
    Spot spot;
    lamp.on_scenery = rooms_.find_spot(x, y, rooms_.is_low(x, y), spot);
    return is_wall;
}

// One on a wall has two bowls with a fire each, and its light is that of both. Where the game keeps a room dark, its light is what one finds the way by. There it only breathes.
void Lighting::burn(const Burning& burning, Lamp& lamp, Burning::Kind kind, int own, float open) const {
    constexpr float kInDark = 0.27f;
    const float left = kInDark + (1 - kInDark) * open;
    Burning::Moment now = burning.at(kind, own, time_, 0, left);
    if (kind == Burning::kWallLamp) {
        const Burning::Moment other = burning.at(kind, own + 1, time_, 0, left);
        now = {(now.light + other.light) / 2, 1, (now.across + other.across) / 2, (now.down + other.down) / 2, (now.up + other.up) / 2};
    }
    lamp.own = own;
    lamp.burns = now.light;
    lamp.wander(now.across * left, now.down * left, now.up * left);
}

// The lamps of a picture burn as their fires do, but all together they keep its light: it changes by about a twentieth at most. Of what is more each gives up its
// part. The flames themselves do not mind.
void Lighting::light_fires() {
    const auto counts = [&](const Fire& fire) { return fire.name % kNamesOfRoom < kRoomLight && !burning_.is_new(fire.lamp.own); };
    float change = 0, weights = 0;
    for (const Fire& fire : fires_) {
        if (!counts(fire)) continue;
        change += (fire.lamp.burns - 1) * fire.weight * fire.present;
        weights += fire.weight * fire.present;
    }
    const float left = weights > 0 ? Burning::left_of(change / weights) : 1;
    for (Fire& fire : fires_) {
        shine(fire.lamp, counts(fire) ? left : 1);
        add(fire.name, fire.lamp, fire.weight, fire.present);
    }
    fires_.clear();
}

// While the game lights a bowl, its lamp is the same as later, only weaker. For the game it burns from the first step on.
void Lighting::light_bowls() {
    world_.lists.each(bowl_, [&](Instance& bowl) {
        if (read_number(bowl.find(dark_), 0) < 0.5) return;
        burning_.light_up((read_whole(bowl.find(room_index_), 0) * kNamesOfRoom + read_whole(bowl.find(light_index_), 0)) * 2);
    });
}

// What goes through the air there in this moment makes them duck in the next picture.
void Lighting::push_flames() {
    if (!draughts_ || draughts_->is_still()) return;
    for (const Lamps::Known& one : lamps_.all()) {
        if (one.lamp.own < 0) continue;
        const Draughts::Air air = draughts_->at(one.lamp.x, one.lamp.y);
        burning_.push(one.lamp.own, air.across, air.down);
    }
}

int Lighting::own_of_flame(double x, double y, int which) const {
    constexpr float kNear = 24;
    const Lamps::Known* nearest = nullptr;
    float far = kNear;
    for (const Lamps::Known& one : lamps_.all()) {
        const float away = one.lamp.own < 0 ? kNear : std::hypot(one.lamp.x - static_cast<float>(x), one.lamp.y - static_cast<float>(y));
        if (away < far) nearest = &one, far = away;
    }
    return nearest ? nearest->lamp.own + which : Burning::own_at(x, y);
}

// At a tall wall the flat picture has the lamp of a light in the way through the door below it, or south of all that one sees of the wall. That one goes to where its flames are.
void Lighting::hang_at_flames(const RoomModel& model, double x, double y, Lamp& lamp) const {
    constexpr double kFar = 12;
    Vector flames;
    if (!rooms_.find_flames(model, x, y, flames) || std::hypot(flames.x - static_cast<double>(lamp.x), flames.y - static_cast<double>(lamp.y)) < kFar) return;
    lamp.x = static_cast<float>(flames.x);
    lamp.y = static_cast<float>(flames.y);
    lamp.z = static_cast<float>(std::min(flames.z, static_cast<double>(floor_at(flames.x, flames.y)) + kHighest) + kOverPlace);
}

// How much of the game's own lamp a guest at its place replaces.
float Lighting::taken_away(double x, double y) const {
    constexpr double kNear = 16;
    float most = 0;
    for (const Guest& guest : guests) {
        if (guest.instead > most && std::hypot(static_cast<double>(guest.lamp.x) - x, static_cast<double>(guest.lamp.y) - y) < kNear) most = guest.instead;
    }
    return most;
}

// The one that the walls of a room stand on.
float Lighting::floor_at(double x, double y) const {
    const RoomModel* const room = rooms_.room_at(x, y);
    return room && room->relief.tall ? kLowerFloor : 0;
}

// A lamp as the game has it. The light of the hall is painted, so there are some that it does not know (NovaArcade_Lamps).
struct Lighting::Known {
    int number;
    bool own;  // is one of those
    double x, y, radius;
    Colour given;
    float top;  // the brightest part of that
    // The dusk of a hall is no lamp, but it shows what is there.
    bool is_dusk() const { return radius > 20; }
    // Torches are white in the game.
    bool is_white() const { return top - std::min({given.red, given.green, given.blue}) < 0.12f; }
    bool is_torch() const { return is_white() && radius > 1.2 && !is_dusk(); }
};

template <typename Work> void Lighting::each_known(const Room& room, const Stage& stage, Work&& work) const {
    const Value* const data = read_item(read_member(global(level_), rooms_name_), room.index);
    const Value *const places = read_member(data, places_), *const colours = read_member(data, colours_), *const hung = read_member(data, hung_);
    const int last = read_whole(read_member(data, last_), -1);
    for (int i = 0;; i++) {
        const bool own = i > last;
        const Value *const at = own ? hung : places, *const from = own ? hung : colours;
        const int first = own ? (i - last - 1) * 6 : i * 3;  // six numbers for each, or three here and three there
        if (own && !read_item(at, first)) break;
        const auto place = [&](int number) { return read_number(read_item(at, first + number), 0); };
        const auto tone = [&](int number) { return static_cast<float>(read_number(read_item(from, first + number + (own ? 3 : 0)), 0)); };
        const Colour given{tone(0), tone(1), tone(2)};
        const Known lamp{i, own, place(0), place(1), place(2), given, highest(given)};
        if (lamp.top >= 0.02f && lamp.radius >= 0.02 && !stage.has_better(lamp.x, lamp.y)) work(lamp);
    }
}

// What the lamps of a dark room show in the flat picture
void Lighting::add_patches(const Room& room, const RoomModel& model, double x, double y, const Stage& stage) {
    if (room.open >= 1) return;
    const float part = static_cast<float>(seen(model, x, y));
    each_known(room, stage, [&](const Known& known) {
        if (known.own) return;
        patches_.push_back({known.x, known.y, kPatch * known.radius, kPatchMiddle * known.top, known.given * (1 / known.top)});
        if (!known.is_dusk()) everywhere_ = everywhere_ + known.given * (kLeastLight * part);
    });
}

void Lighting::each_lamp(const Room& room, const RoomModel& model, double x, double y, const Stage& stage, const Burning* burning, const Put& put) const {
    put_known(room, model, x, y, stage, burning, put);
    put_room_light(room, model, x, y, put);
    put_fires(room, model, stage, burning, put);
}

std::vector<Lamp> Lighting::lamps_in(const RoomModel& model) const {
    std::vector<Lamp> all;
    const double x = (model.left + model.right - TiltedCamera::kWidth) / 2, y = (model.top + model.bottom - TiltedCamera::kHeight) / 2;
    each_lamp(light_in(model), model, x, y, Stage{}, nullptr, [&](int, const Lamp& lamp, float, float) { all.push_back(lamp); });
    return all;
}

void Lighting::put_known(const Room& room, const RoomModel& model, double x, double y, const Stage& stage, const Burning* burning, const Put& put) const {
    const Instance* const link = rooms_.level().first(link_);
    each_known(room, stage, [&](const Known& known) {
        if (known.is_dusk()) return;
        const int i = known.number;
        const bool own = known.own;
        const double radius = known.radius;
        const Colour given = known.given;
        const float top = known.top;
        const double across = known.x - x - TiltedCamera::kWidth / 2, down = known.y - y - TiltedCamera::kHeight / 2;
        const double far = across * across + down * down;
        Lamp lamp;
        const bool hangs = hang(known.x, known.y, lamp);
        lamp.reach = static_cast<float>(std::clamp(48 * radius + 22, 22.0, 150.0));
        const bool white = known.is_white();
        const int flame = (room.index * kNamesOfRoom + i) * 2;
        if (known.is_torch() || (white && burning && burning->is_new(flame))) {
            // In a lit room they make warm islands, and around them everything keeps the colour of its area.
            hang_at_flames(model, known.x, known.y, lamp);
            lamp.colour = Colour{1, 0.62f, 0.28f} * (top * (2.5f + 0.7f * room.open));
            lamp.halo = 0.42f;
            if (burning) burn(*burning, lamp, hangs ? Burning::kWallLamp : Burning::kBowl, flame, room.open);
            lamp.reach *= 1 - 0.26f * room.open;
            // They can go out while something happens.
            const float burns = stage.fire_at(lamp.x, lamp.y);
            if (burns <= 0) return;
            lamp.colour = lamp.colour * burns;
            lamp.halo *= burns;
            lamp.smokes = true;
        } else {
            // In the dark the flat pictures have this colour already. Twice would be too much of it, but bodies of this view only have it from here.
            // In a lit one it is light from outside, which is no paint.
            // What the game paints red glows as any other fire does: the coals and the lava of the mines. In the dark all rock around them is as red as there.
            const bool glows = given.green > 0 && given.green >= given.blue && given.red > 2.2f * std::max(given.green, given.blue);
            const float much = glows ? 1.0f : room.is_arcade ? 0.7f : 0.5f + 0.1f * room.open, grey = (1 - much) * top;
            lamp.colour = (given * much + Colour{grey, grey, grey}) * 1.5f;
            if (glows) {
                const float fire = 1.9f * top * room.open;
                lamp.colour = lamp.colour * (1 - room.open) + Colour{fire, 0.50f * fire, 0.19f * fire};
            }
            lamp.halo = white ? 0.10f : 0.30f;
            if (glows && burning) burn(*burning, lamp, Burning::kLava, flame, room.open);
            // What flies and is white would be as bright as the floor below it.
            if (white && radius <= 0.6 && !own && !room.is_arcade) lamp.colour = lamp.colour * (1 - 0.55f * room.open);
            // The light of a warp begins small and with more than full strength, and would bleach its plate.
            if (!white && top > 1 && radius < 0.9 && !own) lamp.colour = lamp.colour * (1 - room.open * (1 - 1 / (top * top)));
        }
        // Link shall not stand in a mist of light, and neither shall what a moment shows: the heart from a chest below a lamp was pink in it.
        if (link) lamp.halo *= static_cast<float>(std::clamp<double>(std::hypot(lamp.x - link->x, lamp.y - link->y) / 48, 0.25, 1));
        lamp.halo *= 1 - stage.back;
        lamp.flame = lamp.reach >= 70 && lamp.colour.red >= lamp.colour.blue * 2;
        lamp.fixed = true;
        const float rest = own ? 1 - taken_away(known.x, known.y) : 1;
        if (rest <= 0) return;
        lamp.colour = lamp.colour * rest;
        put(room.index * kNamesOfRoom + i, lamp, static_cast<float>(top * radius / (1 + far / 9000)), model.present);
    });
}

// A lit room has some light of its own in its middle, and a house daylight at its door, as much as the picture shows of the room.
void Lighting::put_room_light(const Room& room, const RoomModel& model, double x, double y, const Put& put) const {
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
    lamp.broad = true;
    put(room.index * kNamesOfRoom + kRoomLight, lamp, 0.01f + part, model.present);
    lamp.broad = false;
    if (!model.is_house || !model.has_door) return;
    lamp.x = static_cast<float>(model.door_x);
    lamp.y = static_cast<float>(model.door_y + 2);
    lamp.z = floor + 22;
    lamp.reach = 96;
    lamp.colour = Colour{1.5f, 1.42f, 1.22f} * part;
    lamp.halo = 0.34f;
    lamp.fixed = true;
    put(room.index * kNamesOfRoom + kDoorLight, lamp, 5, model.present);
}

// What burns in the furniture, lava, and the sky before windows that the sun does not stand behind (windows.h).
void Lighting::put_fires(const Room& room, const RoomModel& model, const Stage& stage, const Burning* burning, const Put& put) const {
    if (room.open <= 0) return;
    const float there = model.present * room.open;
    constexpr int kMostFires = kNamesOfRoom - kFireLights, kMostWindows = kFireLights - kWindowLights;
    for (int i = 0; i < std::min(static_cast<int>(model.fires.size()), kMostFires); i++) {
        const RoomFire& fire = model.fires[static_cast<size_t>(i)];
        const float burns = stage.fire_at(fire.x, fire.y);
        if (burns > 0) {
            const bool moves = burning && fire.burns() != Burning::kKinds;
            const Burning::Moment now = moves ? burning->at(fire.burns(), fire.own(), time_) : Burning::Moment{};
            put(room.index * kNamesOfRoom + kFireLights + i, fire.lamp(now), fire.weight(), there * burns);
        }
    }
    if (!model.is_house) return;
    int window = 0;
    for (const RoomWindow& one : model.windows.all) {
        if (one.sunny || one.side == WallFrame::kSouth || window == kMostWindows) continue;
        const RoomWindow::Way before = one.at(0, 0, 16);
        Lamp lamp;
        lamp.x = static_cast<float>(before.x);
        lamp.y = static_cast<float>(before.y);
        lamp.z = static_cast<float>(before.z);
        lamp.reach = 62;
        lamp.colour = {0.20f, 0.25f, 0.34f};
        lamp.halo = 0.12f;
        lamp.fixed = true;
        put(room.index * kNamesOfRoom + kWindowLights + window++, lamp, 1.5f, there);
    }
}

// In the dark Link has the lamp that the game gives him, and in the rain a little light that only this view knows.
void Lighting::add_player_light(int passed) {
    Instance* const link = rooms_.level().first(link_);
    const bool was_there = std::exchange(has_way_, false);
    player_burns_ = lantern_ = 0;
    if (!link) return;
    const Room& here = room_at(link->x, link->y);
    Lamp lamp;
    if (here.rain) {
        // He holds it before him. A gust makes its flame small and restless.
        const float blow = Wind::gust(static_cast<float>(link->x), static_cast<float>(link->y), time_);
        player_burns_ = lantern_ = (1 - 0.22f * blow) * Burning::course(Burning::kInWind, kPlayerLight, time_, blow).light;
        lamp.x = static_cast<float>(link->x) - 2 * blow;
        lamp.y = static_cast<float>(link->y + 5);
        lamp.z = 17;
        lamp.reach = 98;
        lamp.colour = here.mood.room * player_burns_;
        lamp.halo = 0.16f;
    } else {
        const Value* const place = global(link_place_);
        const float top = static_cast<float>(read_number(read_item(global(link_colour_), 0), 0)) * (1 - here.open);
        if (top < 0.02f) return;
        constexpr float kFull = 0.6f;  // of the game, once he is through the door
        lantern_ = std::min(top / kFull, 1.0f);
        const double radius = read_number(read_item(place, 2), 0);
        lamp.x = static_cast<float>(read_number(read_item(place, 0), 0));
        lamp.y = static_cast<float>(read_number(read_item(place, 1), 0));
        lamp.z = floor_at(link->x, link->y) + 18;
        lamp.reach = static_cast<float>(std::clamp(50 * radius, 20.0, 130.0));
        if (radius > 0) patches_.push_back({lamp.x, lamp.y, kPatch * radius, kPatchMiddle * top});
        everywhere_ = everywhere_ + Colour{top, top, top} * kLeastLight;
        // How far one sees by it is the game's. It only breathes.
        player_burns_ = 1 + 0.6f * (Burning::course(Burning::kInHand, kPlayerLight, time_).light - 1);
        lamp.colour = Colour{1.6f, 1.05f, 0.5f} * (top * player_burns_);
        lamp.halo = 0.2f * player_burns_;
    }
    has_way_ = was_there && !fresh_;
    hang_on_player(*link, passed, lamp);
    add(kPlayerLight, lamp, 100);
}

// It comes from the lantern at his belt, which swings by whole pixels, and is behind him while we see his face (NovaLantern.gml). The light goes after it
// softly, or every edge in the room would jump with it. How far one sees in the dark is the game's, and stays around him.
void Lighting::hang_on_player(Instance& player, int passed, Lamp& lamp) {
    constexpr float kAfter = 0.2f, kThere = 0.05f;           // so much of what is missing in each step, until it is so little (pixels)
    constexpr float kFoot = 2, kAway = 2, kHigher = 10;      // his foot below his place, and so far from him and over the flame. Lower it would only graze the floor
    const float x = static_cast<float>(player.x), y = static_cast<float>(player.y), floor = floor_at(player.x, player.y);
    Way to{lamp.x - x, lamp.y - y, lamp.z - floor};
    const Value* const place = player.find(lantern_place_);
    if (read_item(place, 1)) {
        const float down = static_cast<float>(read_number(read_item(place, 1), 0)), side = static_cast<float>(read_number(read_item(place, 2), 1));
        to = {static_cast<float>(read_number(read_item(place, 0), 0)), kFoot + kAway * side, kFoot - down + kHigher};
    }
    const auto follow = [&](float& at, float end) {
        at += (end - at) * eased(kAfter, passed);
        if (!has_way_ || std::abs(end - at) < kThere) at = end;
    };
    follow(way_.across, to.across);
    follow(way_.down, to.down);
    follow(way_.up, to.up);
    has_way_ = true;
    lamp.x = x + way_.across;
    lamp.y = y + way_.down;
    lamp.z = floor + way_.up;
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
    double lit = static_cast<double>(highest(everywhere_));
    for (const Patch& patch : patches_) lit += patch.light(x, y);
    return (open + (1 - open) * static_cast<float>(std::min(lit, 1.0))) * rooms_.shown_at(x, y).light;
}

float Lighting::there_at(double x, double y) const { return rooms_.shown_at(x, y).there; }

// Everything is also lit a little by itself, so that nobody gets lost in the dark.
Colour Lighting::away_from_lamps(double x, double y) const {
    const Mood& mood = room_at(x, y).mood;
    return (mood.ambient * 0.9f + mood.key * (0.62f * moonlight(x, y)) + Colour{0.08f, 0.08f, 0.08f}) * mood.exposure;
}

}  // namespace beyond
