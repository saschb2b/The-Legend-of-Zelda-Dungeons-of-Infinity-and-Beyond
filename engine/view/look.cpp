#include "view/look.h"

#include <algorithm>

#include "view/matter.h"
#include "view/plant_page.h"
#include "view/plants.h"
#include "view/rooms.h"
#include "view/shader_tools.h"

namespace beyond {

void Look::put_lamps() const {
    float places[4 * Lamps::kMost], colours[4 * Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = frame_.lighting.lamps().at(i);
        const float place[4] = {lamp.x, lamp.y, lamp.z, 1 / lamp.reach};
        const float colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, lamp.sum() > 0 ? 1.0f : 0.0f};
        std::copy_n(place, 4, places + 4 * i);
        std::copy_n(colour, 4, colours + 4 * i);
    }
    const TiltedCamera::Way eye = frame_.camera.eye();
    put(graphics_, "LampAt", places);
    put(graphics_, "LampColour", colours);
    put(graphics_, "KeyFrom", frame_.lighting.sun().from);
    put(graphics_, "KeyShine", frame_.lighting.sun().shine);
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
}

void Look::put_night() const {
    const Lighting& lighting = frame_.lighting;
    put(graphics_, "Night", {lighting.sky(), lighting.clouds(), lighting.wet(), frame_.time});
}

void Look::put_room(const Lighting::Room& room, float present) const {
    const Mood& mood = room.mood;
    put(graphics_, "Ambient", mood.ambient);
    put(graphics_, "Key", mood.key);
    put(graphics_, "Strength", {mood.exposure * present, (0.35f + mood.gloss) * present, 0.08f + 0.92f * room.open});
    put(graphics_, "Present", present);
}

void Look::put_ways(const RoomModel& room) const {
    const Lighting::Room& light = frame_.lighting.room(room.index);
    const Mood& mood = light.mood;
    put(graphics_, "Ways", {mood.leaves, mood.clouds, std::min(mood.wind, 1.0f), light.rain ? 1.0f : 0.0f});
    put(graphics_, "Panes", {static_cast<float>(room.left), static_cast<float>(room.top) + 62, mood.panes, 0.6f - 0.45f * light.open});
}

void Look::put_wind() const {
    put_night();
    put(graphics_, "Time", frame_.time);
    put(graphics_, "Wind", {frame_.time, frame_.lighting.mood().wind});
    put(graphics_, "Walker", {static_cast<float>(frame_.link_x), static_cast<float>(frame_.link_y), frame_.has_link ? 1.0f : 0.0f});
}

void Look::put_steps() const {
    float steps[3 * Trail::kPoints];
    for (int i = 0; i < Trail::kPoints; i++) {
        const Trail::Point point = frame_.trail.at(i);
        steps[3 * i] = point.x;
        steps[3 * i + 1] = point.y;
        steps[3 * i + 2] = point.lies;
    }
    put(graphics_, "Steps", steps);
}

void Look::put_matter() const {
    float surfaces[2 * 4 * Matter::kKinds];
    float* to = surfaces;
    for (const Surface& surface : kSurfaces) {
        for (const float value : {surface.gloss, surface.sharp, surface.metal, surface.bump}) *to++ = value;
        to = std::copy(std::begin(surface.grain), std::end(surface.grain), to);
    }
    put(graphics_, "Surfaces", surfaces);
}

void Look::put_plants() const {
    constexpr int kMost = 32;  // that the shaders have room for
    static_assert(kPlantColours * kColoursOfPlant <= kMost);
    float colours[kMost * 4] = {};
    for (int i = 0; i < kPlantColours * kColoursOfPlant; i++) {
        std::copy(std::begin(kPlantPalette[i]), std::end(kPlantPalette[i]), colours + i * 4);
        colours[i * 4 + 3] = kPlantWidths[i / kColoursOfPlant];
    }
    put(graphics_, "Colours", colours);
    if (frame_.plants.canvas()) frame_.plants.put_cells();
}

int Look::picture(Props::Kind kind) const { return kind == Props::kPlants && frame_.plants.canvas() ? frame_.plants.canvas() : frame_.flat; }

void Look::put_patterns() const {
    constexpr const char* kNames[] = {"Noise", "Grain", "Leaves"};
    for (int i = 0; i < ShaderSet::kPatterns; i++) {
        put_texture(graphics_, kNames[i], shaders_.pattern(static_cast<ShaderSet::Pattern>(i)), Graphics::kFiltered | Graphics::kRepeated);
    }
}

void Look::put_flat(Atlas::Place place, Density density) const {
    const Area area = Atlas::area(place);
    put(graphics_, "Flat", {frame_.atlas.x, frame_.atlas.y, static_cast<float>(area.x), static_cast<float>(area.y)});
    put(graphics_, "Canvas", {1.0f / Atlas::kCanvasWidth, 1.0f / Atlas::kCanvasHeight, density.across, density.down});
}

void Look::put_scenery() const {
    put(graphics_, "Stands", {0, 0, 0});
    put(graphics_, "Shaded", {0, 0});
    put_flat(Atlas::kScenery, frame_.density);
}

void Look::put_lean() const {
    const TiltedCamera::Way lean = frame_.camera.lean();
    put(graphics_, "Lean", {lean.x, lean.y, lean.z});
}

}  // namespace beyond
