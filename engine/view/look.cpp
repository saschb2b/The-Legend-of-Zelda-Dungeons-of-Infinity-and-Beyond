#include "view/look.h"

#include <algorithm>
#include <cmath>

#include "view/fire_shadows.h"
#include "view/flora.h"
#include "view/lamp_shade.h"
#include "view/matter.h"
#include "view/plant_page.h"
#include "view/plants.h"
#include "view/returned_light.h"
#include "view/rooms.h"
#include "view/shader_tools.h"
#include "view/snow.h"
#include "view/window_light.h"

namespace beyond {

void Look::put_lamps(Lamps::Floors floors, const Lamp* other) const {
    float places[4 * Lamps::kMost], colours[4 * Lamps::kMost], beside[Lamps::kMost] = {}, hides[Lamps::kMost] = {}, spills[Lamps::kMost] = {};
    const Lamps& lamps = frame_.lighting.lamps();
    int weakest = 0;
    for (int i = 1; i < Lamps::kMost; i++) weakest = lamps.at(i).sum() < lamps.at(weakest).sum() ? i : weakest;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = other && i == weakest ? *other : lamps.at(i);
        const float place[4] = {lamp.x, lamp.y, lamp.z, 1 / lamp.reach};
        // With a flame, or two, and beside that whole number how strongly it burns: so its mirror in water does as it does.
        const float burns = 0.4f * std::clamp(lamp.burns - 1, -1.0f, 1.0f);
        const float colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, lamp.sum() <= 0 ? 0.0f : lamp.broad ? 0.5f : !lamp.flame ? 1.0f : (lamp.pair ? 3.0f : 2.0f) + burns};
        if (lamp.flame && &lamp != other) {
            const LampShade::Fallen fallen = frame_.fires.fallen(i, floors);
            beside[i] = fallen.beside(frame_.moving.taken(i, floors));
            hides[i] = fallen.still;
            spills[i] = (1 - frame_.lighting.room_at(static_cast<double>(lamp.x), static_cast<double>(lamp.y)).open) * std::clamp(3 * fallen.still - 1.3f, 0.0f, 0.85f);
        }
        std::copy_n(place, 4, places + 4 * i);
        std::copy_n(colour, 4, colours + 4 * i);
    }
    const TiltedCamera::Way eye = frame_.camera.eye();
    put(graphics_, "LampAt", places);
    put(graphics_, "LampColour", colours);
    put(graphics_, "Beside", beside);
    put(graphics_, "Hides", hides);
    put(graphics_, "Spills", spills);
    put(graphics_, "KeyFrom", frame_.lighting.sun().from);
    put(graphics_, "KeyShine", frame_.lighting.sun().shine);
    put(graphics_, "KeyBack", frame_.lighting.sun().back);
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
    put(graphics_, "Low", static_cast<float>(frame_.camera.low()));
    put_patches();
}

void Look::put_patches() const {
    const std::vector<Lighting::Patch>& patches = frame_.lighting.patches();
    float numbers[4 * Lighting::kPatches] = {}, hues[3 * Lighting::kPatches] = {}, *to = numbers;
    for (size_t i = 0; i < std::min<size_t>(patches.size(), Lighting::kPatches); i++) {
        const Lighting::Patch& patch = patches[i];
        for (const double value : {patch.x, patch.y, 1 / patch.reach, patch.bright}) *to++ = static_cast<float>(value);
        const float hue[3] = {patch.hue.red, patch.hue.green, patch.hue.blue};
        std::copy_n(hue, 3, hues + 3 * i);
    }
    put(graphics_, "Patches", numbers);
    put(graphics_, "PatchHues", hues);
    put(graphics_, "Everywhere", frame_.lighting.everywhere());
}

float Look::hidden(const Stand& stand) const { return stand.chest >= 0 ? 1 - frame_.lighting.shown_at(stand.middle, stand.spot.y) : 0; }

void Look::put_night() const {
    const Lighting& lighting = frame_.lighting;
    put(graphics_, "Night", {lighting.sky(), lighting.clouds(), lighting.wet(), frame_.time});
    constexpr float kLeast = 0.002f;  // tells the shader that there are sparks in the air
    const Colour burst = lighting.burst(), in_water = lighting.in_puddles();
    const float strong = std::max({burst.red, burst.green, burst.blue}), strength = lighting.fireworks().bursts().empty() ? 0 : std::max(strong, kLeast);
    put(graphics_, "Burst", {in_water.red, in_water.green, in_water.blue, strength});
}

void Look::put_room(const Lighting::Room& room, float present) const {
    const Mood& mood = room.mood;
    put(graphics_, "Ambient", mood.ambient);
    put(graphics_, "Dusk", mood.dusk);
    put(graphics_, "ShadeHue", mood.shade);
    put(graphics_, "Key", mood.key);
    put(graphics_, "FromGround", mood.ground);
    put(graphics_, "Strength", {mood.exposure * present, (0.35f + mood.gloss) * present, 0.08f + 0.92f * room.open});
    put(graphics_, "Present", present);
    put_returned(room.index, 1);
    put_tone(room.tone);
    put_sunlight(room, present);
    put(graphics_, "Nets", mood.nets);
    // In the dark every corner has to be found that the flat picture shows. Without walls only what moves keeps light of lamps from a floor (fire_shadows.h), and everything
    // else that of lamps that do so (roaming_shade.h).
    if (room.walls) put(graphics_, "Between", {mood.walls, mood.corner + (0.9f - mood.corner) * (1 - room.open), mood.thrown});
    else put(graphics_, "Between", {shaders_.have_all() && (frame_.moving.has_any() || frame_.fires.roaming().has_any()) ? 1.0f : 0.0f, 1, 0});
    put(graphics_, "FromFires", {room.from_fires(), room.main_from_fires()});
}

void Look::put_returned(int room, float share) const {
    const ReturnedLight::Taken taken = frame_.returned.taken(room);
    put(graphics_, "Taken", {taken.light.red * share, taken.light.green * share, taken.light.blue * share, taken.there * share});
    put(graphics_, "Burns", taken.burns ? 1.0f : 0.0f);
}

void Look::put_falling(RoomWindow::Style style) const {
    const WindowLight& falls = light_through(style);
    put(graphics_, "Falling", {frame_.time / 100000, falls.water, falls.spread, falls.fades / 100});
}

void Look::put_sunlight(const Lighting::Room& room, float present) const {
    constexpr float kMain = 0.94f;  // of the main light
    const Sunlight& light = room.sunlight;
    const bool is_broad = light.wide > 0, has_sun = light.has_sun();
    if (is_broad) put(graphics_, "Broad", {light.x, light.y, 1 / light.wide, 1 / light.tall});
    else put(graphics_, "Broad", {0, 0, 0, 0});
    put(graphics_, "Pool", {is_broad ? kMain * light.pool : 0, is_broad ? 1 - kMain : 1});
    put(graphics_, "SunFall", {light.across, light.down, 0, room.takes});
    put(graphics_, "Shady", {room.shady, room.rain || room.takes <= 0 ? 0 : room.darker / room.takes});
    put(graphics_, "Darker", room.darker);
    const RoomWindow::Shape& shape = shape_of(light.style);
    put(graphics_, "Pane", {static_cast<float>(light.style), shape.half, shape.tall, static_cast<float>(light.count)});
    constexpr float kSway = 0.021f;  // of leaves in a quiet air
    put(graphics_, "Stir", frame_.time * kSway);
    put_falling(light.style);
    if (!has_sun) return;
    const float far = std::sqrt(light.across * light.across + light.down * light.down + 1);
    put(graphics_, "Sun", room.sun * present);
    put(graphics_, "OnWarm", light_through(light.style).on_warm);
    put(graphics_, "SunWay", {-light.across / far, -light.down / far, 1 / far});
    float places[4 * Sunlight::kMost] = {}, turns[4 * Sunlight::kMost] = {};
    for (int i = 0; i < light.count; i++) {
        const Sunlight::Pane& pane = light.panes[i];
        const float place[4] = {pane.x, pane.y, pane.z, pane.rise};
        std::copy_n(place, 4, places + 4 * i);
        std::copy_n(pane.turn, 4, turns + 4 * i);
    }
    put(graphics_, "PaneAt", places);
    put(graphics_, "PaneTurn", turns);
}

void Look::put_back() const {
    const Mood& mood = frame_.lighting.mood();
    put(graphics_, "Back", mood.back);
    put(graphics_, "Far", {mood.haze.red, mood.haze.green, mood.haze.blue, frame_.lighting.between_walls() * std::min(mood.haze_strength * 2.5f, 1.0f)});
}

void Look::put_ways(const RoomModel& room) const {
    const Lighting::Room& light = frame_.lighting.room(room.index);
    const Mood& mood = light.mood;
    put(graphics_, "Ways", {mood.clouds, std::min(mood.wind, 1.0f), light.rain ? 1.0f : room.snows ? -2.0f : -room.keeps()});
}

// In a dark room one sees less in the floor, and a window as bright as its glass is.
void Look::put_polish(const RoomModel& room, bool upper) const {
    const Lighting::Room& light = frame_.lighting.room(room.index);
    const GroundStyle::Carries& carries = room.ground[upper].carries;
    RoomWindow window;
    window.style = light.sunlight.style;
    const float panes = light.sunlight.has_sun() && !window.is_above() ? carries.panes * light.glass : 0;
    put(graphics_, "Polish", {carries.things * (0.4f + 0.6f * light.open), carries.flames * (0.4f + 0.6f * light.open), panes, carries.rain});
}

void Look::put_wind() const {
    put_night();
    put(graphics_, "Time", frame_.time);
    put(graphics_, "Wind", {frame_.time, frame_.lighting.mood().wind});
    put(graphics_, "Walker", {static_cast<float>(frame_.walked_x), static_cast<float>(frame_.walked_y), frame_.has_link ? 1.0f : 0.0f});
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
    float shining[2 * Matter::kKinds], *last = shining;
    for (const Surface& surface : kSurfaces) {
        *last++ = surface.gloss * std::min(8 - 8 * surface.sharp, 1.0f);
        *last++ = 3 + 110 * surface.sharp * surface.sharp * surface.sharp;  // both as in light_up (shaders.h)
    }
    put(graphics_, "Shining", shining);
}

// Brings the colours of a plant closer to the one in their middle, and that one closer to grey.
static void calm_down(float* colours, float much) {
    float middle[3] = {};
    for (int i = 0; i < kColoursOfPlant * 4; i++) {
        if (i % 4 < 3) middle[i % 4] += colours[i] / kColoursOfPlant;
    }
    const float grey = middle[0] * 0.3f + middle[1] * 0.6f + middle[2] * 0.1f;
    for (int i = 0; i < kColoursOfPlant * 4; i++) {
        if (i % 4 < 3) colours[i] += (middle[i % 4] + (grey - middle[i % 4]) * much - colours[i]) * much;
    }
}

void Look::put_plants() const {
    put_plant_colours(graphics_, frame_.floor, frame_.lighting.snows());
    if (frame_.plants.canvas()) frame_.plants.put_cells();
}

int Look::picture(Props::Kind kind) const { return kind == Props::kPlants && frame_.plants.canvas() ? frame_.plants.canvas() : frame_.flat; }

void Look::put_patterns() const {
    constexpr const char* kNames[] = {"Noise", "Grain", "Leaves", "Bark"};
    for (int i = 0; i < ShaderSet::kPatterns; i++) {
        put_texture(graphics_, kNames[i], shaders_.pattern(static_cast<ShaderSet::Pattern>(i)), Graphics::kFiltered | Graphics::kRepeated);
    }
}

void Look::put_flat(Atlas::Place place, Density density) const {
    const Atlas& atlas = frame_.atlas;
    const Area area = atlas.area(place);
    put(graphics_, "Flat", {atlas.x, atlas.y, static_cast<float>(area.x), static_cast<float>(area.y)});
    put(graphics_, "FlatSize", {static_cast<float>(area.width) - 0.5f, static_cast<float>(area.height) - 0.5f});
    put(graphics_, "Canvas", {1.0f / static_cast<float>(atlas.canvas_width()), 1.0f / static_cast<float>(atlas.canvas_height()), density.across, density.down});
    put(graphics_, "Fine", atlas.fine > 1 ? 1.0f : 0.0f);
}

void Look::put_scenery() const {
    put(graphics_, "Stands", {0, 0, 0});
    put(graphics_, "Tumbled", {0, 0, 0, 0});
    put(graphics_, "Shaded", {0, 0});
    put(graphics_, "Own", 0.0f);
    put(graphics_, "ScreenHue", Colour{});
    put_flat(Atlas::kScenery, frame_.density);
    const Area own = frame_.atlas.area(Atlas::kScenery), over = frame_.atlas.area(Atlas::kOverhead);
    put(graphics_, "Over", {static_cast<float>(over.x - own.x), static_cast<float>(over.y - own.y)});
}

void Look::put_lean() const {
    const TiltedCamera::Way lean = frame_.camera.lean();
    put(graphics_, "Lean", {lean.x, lean.y, lean.z});
}

void put_plant_colours(Graphics& graphics, int floor, bool snows) {
    constexpr int kMost = 60;  // that the shaders have room for
    static_assert(kPlantColours * kColoursOfPlant <= kMost);
    float colours[kMost * 4] = {};
    for (int i = 0; i < kPlantColours * kColoursOfPlant; i++) {
        std::copy(std::begin(kPlantPalette[i]), std::end(kPlantPalette[i]), colours + i * 4);
        colours[i * 4 + 3] = kPlantWidths[i / kColoursOfPlant];
    }
    const Flora& flora = flora_of(floor);
    for (const Flora::Tint& tint : flora.tints) {
        for (int i = 0; i < kColoursOfPlant && tint.width > 0; i++) {
            float* const to = colours + (tint.colours * kColoursOfPlant + i) * 4;
            std::copy(std::begin(tint.shades[i]), std::end(tint.shades[i]), to);
            to[3] = tint.width;
        }
    }
    for (int plant = 0; plant < kPlantColours && flora.calm > 0; plant++) calm_down(colours + plant * kColoursOfPlant * 4, flora.calm);
    // White blossoms are gone in winter. Their place is that of the snow (Leaves::add_clump).
    for (int i = 0; i < 3 && snows; i++) std::copy(std::begin(kSnowOnLeaves[i]), std::end(kSnowOnLeaves[i]), colours + (kWhiteColours * kColoursOfPlant + i) * 4);
    put(graphics, "Colours", colours);
    // Wood and what lies on it: in its furrows, on its plates and on their edges, moss, the ground at its foot, and lichen
    constexpr struct {
        Colour colour;
        Matter::Kind like;
    } kWood[] = {{{0.228f, 0.160f, 0.108f}, Matter::kWood}, {{0.700f, 0.495f, 0.297f}, Matter::kWood}, {{0.985f, 0.778f, 0.495f}, Matter::kWood},
                 {{0.275f, 0.375f, 0.135f}, Matter::kLeaves}, {{0.150f, 0.118f, 0.092f}, Matter::kWood}, {{0.560f, 0.610f, 0.500f}, Matter::kWood}};
    float wood[3 * std::size(kWood)], *next = wood;
    const Tone tone = tone_of(floor);
    for (const auto& [colour, like] : kWood) {
        const Colour there = toned(tone, colour, like);
        for (const float value : {there.red, there.green, there.blue}) *next++ = value;
    }
    put(graphics, "Wood", wood);
}

void put_tone(Graphics& graphics, const Tone& tone) {
    // What two or three parts of a colour become together, without what each becomes alone, so that a pixel only adds it all up
    const Colour yellow = tone.yellow - tone.red - tone.green, cyan = tone.cyan - tone.green - tone.blue, magenta = tone.magenta - tone.blue - tone.red;
    const Colour white = tone.white - tone.red - tone.green - tone.blue - yellow - cyan - magenta;
    float colours[3 * 8], *to = colours;
    for (const Colour& colour : {tone.red, tone.green, tone.blue, yellow, cyan, magenta, white, Colour{tone.pale, tone.much, 0}}) {
        for (const float value : {colour.red, colour.green, colour.blue}) *to++ = value;
    }
    put(graphics, "Tones", colours);
    float families[4 * Matter::kKinds], *next = families;
    for (int matter = 0; matter < Matter::kKinds; matter++) {
        const Family family = family_of(tone, static_cast<Matter::Kind>(matter));
        for (const float value : {family.much, family.full, family.light, family.own}) *next++ = value;
    }
    put(graphics, "Families", families);
}

}  // namespace beyond
