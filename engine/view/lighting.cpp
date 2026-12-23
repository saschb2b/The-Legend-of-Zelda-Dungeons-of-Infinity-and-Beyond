#include "view/lighting.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/moment.h"
#include "view/read.h"
#include "view/rooms.h"
#include "world/world.h"

namespace beyond {

namespace {

// Names of lamps. The game's own in a room count from 0 to 47.
constexpr int kNamesOfRoom = 64, kRoomLight = 48, kDoorLight = 49, kPlayerLight = -1, kMomentLight = -2;

float highest(const Colour& colour) { return std::max({colour.red, colour.green, colour.blue}); }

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
      boss_room_(world.memory.names.number("RoomIndex_Boss")),
      link_(find_object(world.game, "oLink")), intro_(find_object(world.game, "oIntro")), mood_(mood_of(1)) {}

const Value* Lighting::global(Name name) const { return world_.scripts.globals().find(name); }

void Lighting::clear() {
    shown_.clear();
    fresh_ = true;
}

void Lighting::update(double x, double y, int64_t time, const Moment& moment, Quality quality) {
    x_ = x;
    y_ = y;
    // The rain falls as long as the game shows the night in front of the castle. In a flash it switches its own light off.
    rain_ = intro_ >= 0 && world_.first(intro_);
    flash_ = rain_ && read_number(global(game_light_), 1) < 0.5;
    const float found = moment.strength();
    dimmed_ = 1 - 0.45f * found;
    const auto gone = [&](const Room& room) {
        return std::none_of(rooms_.all().begin(), rooms_.all().end(), [&](const RoomModel& model) { return model.shown && model.index == room.index; });
    };
    shown_.erase(std::remove_if(shown_.begin(), shown_.end(), gone), shown_.end());
    const int floor = read_whole(read_member(global(level_), floor_), 1);
    if (floor != on_floor_) clear();  // the stairs lead to other rooms with the same numbers
    on_floor_ = floor;
    for (const RoomModel& model : rooms_.all()) {
        if (!model.shown) continue;
        Room& light = update_room(model, floor, found);
        if (quality == Quality::kSmallest) light.mood = mood_without_light(model.is_house);
    }
    mix_moods(x, y);
    if (quality == Quality::kSmallest) return;

    lamps_.begin(fresh_);
    for (const RoomModel& model : rooms_.all()) {
        if (!model.shown) continue;
        const Room& light = room(model.index);
        add_lamps(light, x, y, time);
        add_room_light(light, model, x, y);
    }
    add_player_light();
    if (found > 0) {
        Lamp lamp;
        lamp.x = static_cast<float>(moment.x());
        lamp.y = static_cast<float>(moment.y() - 6);
        lamp.z = static_cast<float>(moment.z() + 58);
        lamp.reach = 96;
        lamp.colour = Colour{1.20f, 1.02f, 0.74f} * found;
        lamps_.add(kMomentLight, lamp, 200);
    }
    lamps_.choose();
    fresh_ = false;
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

Lighting::Room& Lighting::update_room(const RoomModel& model, int floor, float moment) {
    const Value* const data = read_item(read_member(global(level_), rooms_name_), model.index);
    const float open = read_number(read_member(data, dark_), 0) > 0.5 ? 0.0f : 1.0f;
    auto found = std::find_if(shown_.begin(), shown_.end(), [&](const Room& room) { return room.index == model.index; });
    if (found == shown_.end()) {
        shown_.push_back({model.index, open, false, {}});
        found = shown_.end() - 1;
    }
    Room& room = *found;
    constexpr float kPace = 0.05f;
    room.open = std::clamp(open, room.open - kPace, room.open + kPace);
    room.rain = rain_ && !model.relief.indoors;
    Mood& mood = room.mood;
    mood = room.rain ? mood_of_the_rain() : model.is_house ? mood_of_a_house() : kind_of_mood(model.index, floor);
    if (model.relief.indoors) {
        mood.leaves = mood.clouds = mood.wind = 0;
        if (mood.panes == 0) mood.beam_strength = 0;
    } else {
        mood.panes = 0;
    }
    if (room.rain && flash_) {
        // Lightning is a strong main light for as long as the flash of the flat picture.
        mood.key = {1.9f, 2.1f, 2.5f};
        mood.ambient = {0.26f, 0.32f, 0.46f};
    }
    // In the dark the game's own light counts. What this view adds would only make it grey.
    mood.panes *= room.open * (1 - moment);
    mood.beam_strength *= room.open * (1 - moment);
    mood.haze_strength *= 0.12f + 0.88f * room.open;
    mood.mist *= 0.05f + 0.95f * room.open;
    mood.polish *= 0.4f + 0.6f * room.open;
    mood.water *= room.open;
    mood.back = mood.back * (room.open * (1 - 0.7f * moment));
    mood.key = mood.key * (room.open * (1 - 0.55f * moment));
    const float lifted = 1 - room.open;
    mood.ambient = (mood.ambient * (0.35f + 0.65f * room.open) + Colour{lifted, lifted, lifted}) * (1 - 0.42f * moment);
    return room;
}

// The air has the moods of all rooms in the picture, each as much as is seen of it. So nothing jumps while the camera moves over.
void Lighting::mix_moods(double x, double y) {
    double all = 0;
    for (const RoomModel& model : rooms_.all()) {
        if (!model.shown) continue;
        const double here = seen(model, x, y);
        if (here <= 0 && (all > 0 || shown_.size() > 1)) continue;
        all += std::max(here, 1.0);
        const float part = static_cast<float>(std::max(here, 1.0) / all);
        const Room& light = room(model.index);
        mood_ = mix(mood_, light.mood, part);
        open_ += (light.open - open_) * part;
    }
}

const Lighting::Room& Lighting::room_at(double x, double y) const {
    const RoomModel* nearest = nullptr;
    double least = 0;
    for (const RoomModel& model : rooms_.all()) {
        if (!model.shown) continue;
        const double away = std::max({model.left - x, x - model.right, 0.0}) + std::max({model.top - y, y - model.bottom, 0.0});
        if (!nearest || away < least) {
            nearest = &model;
            least = away;
        }
    }
    return nearest ? room(nearest->index) : none_;
}

// --- Lamps -----------------------------------------------------------------------------------------------------------

void Lighting::add(int name, Lamp lamp, float weight) {
    // Of one that is further away nothing arrives in the picture.
    constexpr double kCorner = 200;
    if (std::hypot(lamp.x - x_ - TiltedCamera::kWidth / 2, lamp.y - y_ - TiltedCamera::kHeight / 2) > kCorner + lamp.reach) return;
    lamp.casts = lamp.sum() >= 0.8f;
    lamp.colour = lamp.colour * dimmed_;
    lamps_.add(name, lamp, weight);
}

void Lighting::add_lamps(const Room& room, double x, double y, int64_t time) {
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
        const double across = place(0) - x - TiltedCamera::kWidth / 2, down = place(1) - y - TiltedCamera::kHeight / 2;
        const double far = across * across + down * down;
        Lamp lamp;
        lamp.x = static_cast<float>(place(0));
        lamp.y = static_cast<float>(place(1));
        const bool lower = rooms_.is_low(place(0), place(1));
        lamp.z = static_cast<float>(std::min(rooms_.height_at(place(0), place(1), lower), 20.0)) + Lamp::kAbove;
        Spot spot;
        lamp.on_scenery = rooms_.find_spot(place(0), place(1), lower, spot);
        lamp.reach = static_cast<float>(std::clamp(48 * radius + 22, 22.0, 150.0));
        const bool white = top - low < 0.12f;
        if (white && radius > 1.2) {
            // Torches are white in the game.
            const double beat = static_cast<double>(time), flicker = 1 + 0.05 * std::sin(beat * 0.23 + i * 2.1) + 0.04 * std::sin(beat * 0.41 + i * 4.7);
            lamp.colour = Colour{1, 0.64f, 0.31f} * (top * 2.5f * static_cast<float>(flicker));
            lamp.halo = 0.42f;
        } else {
            // In the dark the flat pictures have this colour already. Twice would be too much of it.
            const float grey = 0.8f * (1 - room.open) * top;
            lamp.colour = (given * (1 - 0.8f * (1 - room.open)) + Colour{grey, grey, grey}) * 1.5f;
            lamp.halo = white ? 0.10f : 0.30f;
        }
        // Link shall not stand in a mist of light.
        if (link) lamp.halo *= static_cast<float>(std::clamp<double>(std::hypot(lamp.x - link->x, lamp.y - link->y) / 48, 0.25, 1));
        lamp.flame = lamp.reach >= 70 && lamp.colour.red >= lamp.colour.blue * 2;
        add(room.index * kNamesOfRoom + i, lamp, static_cast<float>(top * radius / (1 + far / 9000)));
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
    lamp.z = 74;
    lamp.reach = static_cast<float>(std::clamp(std::max(width, height) * 0.75, 120.0, 260.0));
    lamp.colour = room.mood.room * part;
    add(room.index * kNamesOfRoom + kRoomLight, lamp, 0.01f + part);
    if (!model.is_house || !model.has_door) return;
    lamp.x = static_cast<float>(model.door_x);
    lamp.y = static_cast<float>(model.door_y + 2);
    lamp.z = 22;
    lamp.reach = 96;
    lamp.colour = Colour{1.5f, 1.42f, 1.22f} * part;
    lamp.halo = 0.34f;
    add(room.index * kNamesOfRoom + kDoorLight, lamp, 5);
}

// In the dark Link has the lamp that the game gives him, and in the rain a little light that only this view knows.
void Lighting::add_player_light() {
    Instance* const link = world_.first(link_);
    if (!link) return;
    const Room& here = room_at(link->x, link->y);
    Lamp lamp;
    if (here.rain) {
        lamp.x = static_cast<float>(link->x);
        lamp.y = static_cast<float>(link->y - 2);
        lamp.z = 22;
        lamp.reach = 88;
        lamp.colour = here.mood.room;
        lamp.halo = 0.10f;
    } else {
        const Value* const place = global(link_place_);
        const float top = static_cast<float>(read_number(read_item(global(link_colour_), 0), 0)) * (1 - here.open);
        if (top < 0.02f) return;
        lamp.x = static_cast<float>(read_number(read_item(place, 0), 0));
        lamp.y = static_cast<float>(read_number(read_item(place, 1), 0));
        lamp.z = 18;
        lamp.reach = static_cast<float>(std::clamp(50 * read_number(read_item(place, 2), 0), 20.0, 130.0));
        lamp.colour = Colour{1.6f, 1.05f, 0.5f} * top;
        lamp.halo = 0.2f;
    }
    add(kPlayerLight, lamp, 100);
}

// Everything is also lit a little by itself, so that nobody gets lost in the dark.
Colour Lighting::away_from_lamps(double x, double y) const {
    const Mood& mood = room_at(x, y).mood;
    return mood.ambient * 0.9f + mood.key * 0.62f + Colour{0.08f, 0.08f, 0.08f};
}

Lighting::Figure Lighting::figure(double x, double y, double z) const {
    Figure figure;
    figure.light = away_from_lamps(x, y);
    figure.edge = room_at(x, y).mood.key * 0.45f;
    figure.across = figure.down = -0.75f;
    float best = 0;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lamps_.at(i);
        const Lamp::Arrival light = lamp.arrive(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z + 8));
        if (light.part <= 0) continue;
        const float far = std::max(std::hypot(light.across, light.down), 1.0f);
        // Light from behind only reaches the edges.
        figure.light = figure.light + lamp.colour * (light.part * (0.62f + 0.25f * light.down / far));
        const float strong = light.part * lamp.sum();
        if (strong <= best || far <= 6) continue;
        best = strong;
        figure.edge = lamp.colour * (std::min(light.part * 1.5f, 1.0f) * 0.9f);
        figure.across = light.across / far;
        figure.down = (light.down * static_cast<float>(TiltedCamera::kCosine) - 10) / far;
    }
    // The edges are the black lines around the drawings. They get brighter, but stay lines.
    constexpr float kMostEdge = 1.2f;
    figure.edge = figure.edge * std::min(kMostEdge / std::max(highest(figure.edge), 0.01f), 1.0f);
    // Too much light at one place would only turn everything white, and too much of one colour would hide a figure's own ones.
    const float top = highest(figure.light), least = 0.88f * top;
    figure.light = {std::max(figure.light.red, least), std::max(figure.light.green, least), std::max(figure.light.blue, least)};
    figure.light = figure.light * (1 / (1 + 0.72f * std::max(top - 1, 0.0f)));
    return figure;
}

}  // namespace beyond
