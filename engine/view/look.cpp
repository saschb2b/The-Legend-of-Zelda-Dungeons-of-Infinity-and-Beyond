#include "view/look.h"

#include <algorithm>
#include <cmath>

#include "view/fire_shadows.h"
#include "view/flora.h"
#include "view/lamp_shade.h"
#include "view/leaf_shade.h"
#include "view/matter.h"
#include "view/openings.h"
#include "view/plant_page.h"
#include "view/plants.h"
#include "view/returned_light.h"
#include "view/rooms.h"
#include "view/season_leaves.h"
#include "view/shader_tools.h"
#include "view/snow.h"
#include "view/stage.h"
#include "view/window_light.h"
#include "view/window_uniforms.h"

namespace beyond {

namespace {

// Where one sees the main light in what shines. Between walls light comes from everywhere above and has no side: an eye that goes around the player sees it
// ahead of itself, wherever it looks, as that of the game does.
TiltedCamera::Way shining_from(const Lighting& lighting, const TiltedCamera& camera) {
    const float (&own)[3] = lighting.sun().shine;
    if (!camera.is_around()) return {own[0], own[1], own[2]};
    constexpr float kAhead = 0.76f, kAside = -0.34f, kUp = 0.554f;
    const TiltedCamera::Way ahead = camera.ahead();
    const float inside = lighting.between_walls(), open = 1 - inside;
    const float x = own[0] * open + (ahead.x * kAhead - ahead.y * kAside) * inside, y = own[1] * open + (ahead.y * kAhead + ahead.x * kAside) * inside, z = own[2] * open + kUp * inside;
    const float length = std::max(std::sqrt(x * x + y * y + z * z), 0.01f);
    return {x / length, y / length, z / length};
}

// Its colour, and whether it burns with a flame, or two. Beside that whole number stands how strongly: so its mirror in water does as it does.
void copy_colour(const Lamp& lamp, float* to) {
    const float burns = 0.4f * std::clamp(lamp.burns - 1, -1.0f, 1.0f);
    const float colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, lamp.sum() <= 0 ? 0.0f : lamp.broad ? 0.5f : !lamp.flame ? 1.0f : (lamp.pair ? 3.0f : 2.0f) + burns};
    std::copy_n(colour, 4, to);
}

}  // namespace

void Look::put_lamps(Lamps::Floors floors, const std::vector<Lamp>& others) const {
    float places[4 * Lamps::kMost], colours[4 * Lamps::kMost], beside[Lamps::kMost] = {}, hides[Lamps::kMost] = {}, spills[Lamps::kMost] = {};
    const std::array<const Lamp*, Lamps::kMost> lamps = frame_.lighting.lamps().with(others);
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = *lamps[static_cast<size_t>(i)];
        const float place[4] = {lamp.x, lamp.y, lamp.z, 1 / lamp.reach};
        if (lamp.flame && &lamp == &frame_.lighting.lamps().at(i)) {
            const LampShade::Fallen fallen = frame_.fires.fallen(i, floors);
            beside[i] = fallen.beside(frame_.moving.taken(i, floors));
            hides[i] = fallen.still;
            spills[i] = (1 - frame_.lighting.room_at(static_cast<double>(lamp.x), static_cast<double>(lamp.y)).open) * std::clamp(3 * fallen.still - 1.3f, 0.0f, 0.85f);
        }
        std::copy_n(place, 4, places + 4 * i);
        copy_colour(lamp, colours + 4 * i);
    }
    const TiltedCamera::Way eye = frame_.camera.eye(), shine = shining_from(frame_.lighting, frame_.camera);
    put(graphics_, "LampAt", places);
    put(graphics_, "LampColour", colours);
    put(graphics_, "Beside", beside);
    put(graphics_, "Hides", hides);
    put(graphics_, "Spills", spills);
    put(graphics_, "KeyFrom", frame_.lighting.sun().from);
    put(graphics_, "KeyShine", {shine.x, shine.y, shine.z});
    put(graphics_, "KeyBack", frame_.lighting.sun().back);
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
    put(graphics_, "Low", static_cast<float>(frame_.camera.low()));
    put_patches(others);
}

void Look::put_lamps_near(double from, double to) const {
    float colours[4 * Lamps::kMost] = {};
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = frame_.lighting.lamps().at(i);
        const double y = static_cast<double>(lamp.y), reach = static_cast<double>(lamp.reach);
        if (y + reach > from && y - reach < to) copy_colour(lamp, colours + 4 * i);
    }
    put(graphics_, "LampColour", colours);
}

// The game knows nothing of these, so in a dark room it does not show what they light. They come first, because there may be too many.
void Look::put_patches(const std::vector<Lamp>& others) const {
    constexpr double kWide = 1.7, kBright = 0.7;  // The lamp itself has an end, and up there one is far above the floor (shown_high in body_shaders.h).
    std::vector<Lighting::Patch> patches = frame_.lighting.patches();
    for (const Lamp& other : others) {
        const Colour hue = Colour{0.5f, 0.5f, 0.5f} + other.colour * (0.5f / std::max({other.colour.red, other.colour.green, other.colour.blue, 0.001f}));  // half of its own
        patches.insert(patches.begin(), {static_cast<double>(other.x), static_cast<double>(other.y), kWide * static_cast<double>(other.reach), kBright * static_cast<double>(other.sum()), hue});
    }
    float numbers[4 * Lighting::kPatches] = {}, hues[3 * Lighting::kPatches] = {}, *to = numbers;
    for (size_t i = 0; i < std::min<size_t>(patches.size(), Lighting::kPatches); i++) {
        const Lighting::Patch& patch = patches[i];
        for (const double value : {patch.x, patch.y, 1 / patch.reach, patch.hangs}) *to++ = static_cast<float>(value);
        const float bright = static_cast<float>(patch.bright), hue[3] = {bright * patch.hue.red, bright * patch.hue.green, bright * patch.hue.blue};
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
    // The light map of the smaller qualities takes a little less from the side walls.
    const bool lake = room.sunlight.has_sun() && room.sunlight.style == RoomWindow::kLake && !shaders_.have_all() && room.sunlight.wide < 180;
    put(graphics_, "Ambient", mood.ambient * (lake ? 1.25f : 1));
    put(graphics_, "Dusk", mood.dusk);
    put(graphics_, "ShadeHue", mood.shade);
    put(graphics_, "Key", mood.key * (lake ? 1.23f : 1));
    put(graphics_, "FromGround", mood.ground);
    put(graphics_, "Strength", {mood.exposure * present, (0.35f + mood.gloss) * present, 0.08f + 0.92f * room.open, room.dusk});
    put(graphics_, "Present", present);
    put(graphics_, "Soaked", {room.soaked, room.drops, room.dusk, room.awake});
    put(graphics_, "Homes", frame_.lighting.homes());
    put(graphics_, "Overcast", room.overcast);
    put(graphics_, "LowSun", {room.low, room.golden, room.grey, room.moved});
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

void Look::put_pictures(const Lighting::Room& room, float floor) const {
    const SunOnFloor sun = room.sun_on(floor);
    float places[4 * Sunlight::kMost] = {}, turns[4 * Sunlight::kMost] = {};
    for (int i = 0; i < sun.count; i++) {
        const SunPicture& picture = sun.pictures[i];
        const float place[] = {picture.x, picture.y, picture.half, picture.tall};
        std::copy(std::begin(place), std::end(place), places + 4 * i);
        std::copy(std::begin(picture.turn), std::end(picture.turn), turns + 4 * i);
    }
    put(graphics_, "PictureAt", places);
    put(graphics_, "PictureTurn", turns);
    put(graphics_, "PictureLight", sun.light);
    put(graphics_, "ThrownAround", sun.thrown);
}

void Look::put_falling(RoomWindow::Style style) const {
    const WindowLight& falls = light_through(style);
    put(graphics_, "Falling", {frame_.time / 100000, falls.water, falls.spread, falls.fades / 100});
}

void Look::put_opening(RoomWindow::Style style, float far) const {
    constexpr float kNever = 1000, kInAir = 1.6f;  // The bars of a tall window are too narrow to stand in the air as lines.
    const Opening* const opening = opening_of(style);
    const Opening::Panes panes = opening ? opening->panes : Opening::Panes{};
    put(graphics_, "Others", {panes.colour.red, panes.colour.green, panes.colour.blue, panes.others});
    if (!opening) return put(graphics_, "Cut", {0, 0, far, kInAir});
    const Opening::Bars &upright = opening->upright, &level = opening->level;
    const bool has_upright = upright.half > 0, has_level = level.half > 0;
    put(graphics_, "Cut", {opening->round, has_upright ? opening->has_middle ? 0 : upright.apart / 2 : kNever / 2, far, opening->in_air});
    put(graphics_, "Grid", {has_upright ? upright.apart : kNever, upright.half, has_level ? level.apart : kNever, level.half});
    put(graphics_, "Bend", {opening->arch(), opening->bend.narrows, opening->bend.within > 0 ? 1 / opening->bend.within : 0, opening->bend.sways});
}

void Look::put_sunlight(const Lighting::Room& room, float present) const {
    constexpr float kMain = 0.94f;  // of the main light
    const Sunlight& light = room.sunlight;
    const bool is_broad = light.wide > 0, has_sun = light.has_sun();
    if (is_broad) put(graphics_, "Broad", {light.x, light.y, 1 / light.wide, 1 / light.tall});
    else put(graphics_, "Broad", {0, 0, 0, 0});
    put(graphics_, "Pool", {is_broad ? kMain * light.pool : 0, is_broad ? 1 - kMain : 1});
    put(graphics_, "SunFall", {light.across, light.down, light.near, room.takes});
    put(graphics_, "Shady", {room.shady, room.rain || room.takes <= 0 ? 0 : room.darker / room.takes});
    put(graphics_, "Darker", room.darker);
    put(graphics_, "Settled", room.is_settled ? 1.0f : 0.0f);
    put(graphics_, "ThrownAround", room.is_settled ? 0.0f : std::max(thrown_around(light, room.sun), thrown_around(room.below.sunlight, room.below.sun)));
    // Whoever goes by with a light behind the openings of a room may do so where no other light falls in. All that has the light of windows shall ask for that one, too:
    // then there is one, and nothing is below it.
    const Rounds& rounds = frame_.lighting.rounds(room.index);
    const WindowUniforms panes(light, room.below.sunlight, rounds);
    const RoomWindow::Style style = panes.style;
    const RoomWindow::Shape& shape = shape_of(style);
    put(graphics_, "Pane", {static_cast<float>(style), shape.half, shape.tall, static_cast<float>(panes.count)});
    put_opening(style, rounds.far);
    const Watcher& watcher = frame_.lighting.watcher();
    put(graphics_, "Watcher", {style == RoomWindow::kNarrow ? 0.0f : watcher.seen(room.index), watcher.lower(), static_cast<float>(watcher.window())});
    put(graphics_, "Passing", {rounds.x, rounds.y, rounds.z, panes.passing});
    // In the lighter qualities the same place of the canvas has the warm part of what falls through the windows below the openings, or what falls through other panes of
    // these, and that is no more than this beside the light of all.
    const Opening* const opening = opening_of(style);
    const Lighting::Room::Below& below = room.below;
    const bool has_below = below.sunlight.has_sun(), has_others = opening && has_sun;
    const Colour also = rounds.is_there() ? rounds.colour : has_below ? below.warm() : has_others ? both(room.sun, opening->panes.colour) + room.sun * -1 : Colour{};
    put(graphics_, "PassingLight", {also.red, also.green, also.blue, rounds.above});
    if (rounds.is_there()) put(graphics_, "PassingRow", rounds.row);
    put(graphics_, "BelowFall", {below.sunlight.across, below.sunlight.down, static_cast<float>(panes.below), light_through(below.sunlight.style).spread});
    if (style == RoomWindow::kLake && has_sun) {
        float rows[Sunlight::kRows * 4] = {};
        int count_rows = 0;
        for (const Sunlight::Row& row : light.rows) {
            if (count_rows >= Sunlight::kRows) break;
            float* const data = rows + 4 * count_rows++;
            data[0] = row.wall;
            data[1] = row.first;
            data[2] = row.side == WallFrame::kNorth ? row.pitch : -row.pitch;
            data[3] = static_cast<float>(row.side == WallFrame::kEast ? -row.count : row.count);
        }
        put(graphics_, "Arches", rows);
        put(graphics_, "AcrossLake", {static_cast<float>(count_rows), light.fish, light.shadow, static_cast<float>(light.side)});
    }
    if (has_below || style == RoomWindow::kStained || style == RoomWindow::kLake) {
        float daylight[2 * Sunlight::kMost] = {};
        for (int i = 0; i < light.count; i++) daylight[2 * i] = light.panes[i].daylight;
        for (int i = 0; i < below.sunlight.count; i++) daylight[2 * i + 1] = below.sunlight.panes[i].daylight * (below.sunlight.panes[i].window.side == WallFrame::kEast ? -1 : 1);
        put(graphics_, "Daylight", daylight);
    }
    if (has_below) {
        put(graphics_, "BelowSun", below.sun);
        put(graphics_, "BelowPane", {shape_of(below.sunlight.style).half, shape_of(below.sunlight.style).tall});
        put_panes("BelowAt", "BelowTurn", below.sunlight);
    }
    const float kSway = style == RoomWindow::kBreach ? SunRays::kSway : 0.021f;  // of leaves in a quiet air
    put(graphics_, "Stir", frame_.time * kSway);
    if (style == RoomWindow::kBreach && has_sun) {
        put(graphics_, "Rays", sun_rays(room.index, light.panes[0].window, frame_.time * kSway).here);
        const float reach = -light.panes[0].rise * light.down;
        put(graphics_, "Clearing", {reach, reach * shape.tall});
    }
    put_falling(style);
    if (panes.count == 0) return;
    const float across = has_sun ? light.across : 0, down = has_sun ? light.down : 1, far = std::sqrt(across * across + down * down + 1);
    // What comes through a tree is weaker in the lighter qualities, where its leaves take less of it (leaf_shade.cpp).
    constexpr float kThroughTree = 0.68f;
    put(graphics_, "Sun", !has_sun ? Colour{} : room.sun * (opening && opening->leaves > 0 && !shaders_.have_all() ? present * kThroughTree : present));
    // Water shows a window as bright as its light. What a storey has built behind an opening is darker than that, and nothing is brighter in a mirror than it is itself.
    constexpr float kInWater = 1.1f;  // `panes_in` takes a good third of that.
    const bool has_storey = opening && opening->by_storey;
    put(graphics_, "SeenFoot", !has_sun ? Colour{} : has_storey ? opening->low * (kInWater * room.glass * present) : room.sun * present);
    put(graphics_, "SeenTop", !has_sun ? Colour{} : has_storey ? opening->high * (kInWater * room.glass * present) : room.sun * present);
    put(graphics_, "OnWarm", light_through(style).on_warm);
    put(graphics_, "SunWay", {-across / far, -down / far, 1 / far});
    put_panes("PaneAt", "PaneTurn", light);
    put_walls(light);
}
// What is in its way: all that begins on the left, then where that ends, the same from above, and how high it is
void Look::put_walls(const Sunlight& light) const {
    constexpr float kNone = -1000;
    float solids[5 * Sunlight::kWalls] = {};
    for (int i = 0; i < Sunlight::kWalls; i++) {
        const LightWall& wall = light.walls[i];
        const float numbers[5] = {wall.left, wall.right, wall.top, wall.bottom, i < light.standing ? wall.high : kNone};
        for (int number = 0; number < 5; number++) solids[number * Sunlight::kWalls + i] = numbers[number];
    }
    put(graphics_, "Solids", solids);
}

void Look::put_watcher(int room, const RoomWindow& window) const {
    const Watcher& watcher = frame_.lighting.watcher();
    put(graphics_, "Watcher", {watcher.seen(room, window), watcher.lower(), 0});
}

void Look::put_panes(const char* at, const char* turned, const Sunlight& light) const {
    constexpr float kNowhere = -10000;
    float places[4 * Sunlight::kMost] = {0, 0, kNowhere, 0}, turns[4 * Sunlight::kMost] = {};
    for (int i = 0; i < light.count; i++) {
        const Sunlight::Pane& pane = light.panes[i];
        const float place[4] = {pane.x, pane.y, pane.z, pane.rise};
        std::copy_n(place, 4, places + 4 * i);
        std::copy_n(pane.turn, 4, turns + 4 * i);
    }
    put(graphics_, at, places);
    put(graphics_, turned, turns);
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

void Look::put_passage(const WayLight& passage) const {
    put(graphics_, "Passage", {static_cast<float>(passage.across), static_cast<float>(passage.down), passage.border, passage.light});
    put(graphics_, "Along", {passage.middle, passage.light < 1 ? passage.half : 0, passage.length});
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
    float walkers[3 * Heroes::kMost] = {}, *to = walkers;
    for (const Heroes::Place& hero : frame_.heroes) {
        for (const float value : {static_cast<float>(hero.seen_x), static_cast<float>(hero.seen_y), 1.0f}) *to++ = value;
    }
    put(graphics_, "Walkers", walkers);
}

void Look::put_steps() const {
    float steps[3 * Trail::kPoints], *to = steps;
    for (const Trail::Point& point : lay_ways(frame_.trails, frame_.heroes)) {
        for (const float value : {point.x, point.y, point.lies}) *to++ = value;
    }
    put(graphics_, "Steps", steps);
}

void Look::put_matter() const {
    float surfaces[2 * 4 * Matter::kKinds];
    float* to = surfaces;
    for (const Surface& surface : kSurfaces) {
        for (const float value : {surface.gloss, surface.sharp, surface.metal, surface.bump}) *to++ = value;
        to = std::copy(std::begin(surface.grain), std::end(surface.grain), to);
        if (surface.small > 0) to[-1] = -surface.small;  // nothing that is polished is woven
    }
    put(graphics_, "Surfaces", surfaces);
    // The corners of bodies have as many values in the lighter qualities as some phones take. So the small light is the whole number before the gloss.
    float shining[2 * Matter::kKinds], *last = shining;
    for (const Surface& surface : kSurfaces) {
        *last++ = surface.gloss * std::min(8 - 8 * surface.sharp, 1.0f) / 4 + std::round(100 * surface.small);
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
    const bool is_around = graphics_.shader() == shaders_[ShaderSet::kAroundPlant];
    const Heroes::Place first = frame_.heroes.empty() ? Heroes::Place{} : frame_.heroes.first();
    put_plant_colours(graphics_, frame_.floor, frame_.lighting.snows(), frame_.lighting.season(), is_around ? &frame_.lighting.room_at(first.seen_x, first.seen_y).tone : nullptr);
    if (frame_.plants.canvas()) frame_.plants.put_cells();
}

int Look::picture(Props::Kind kind) const { return kind == Props::kPlants && frame_.plants.canvas() ? frame_.plants.canvas() : frame_.flat; }

void Look::put_patterns() const {
    constexpr const char* kNames[] = {"Noise", "Grain", "Leaves", "Bark"};
    for (int i = 0; i < ShaderSet::kPatterns; i++) {
        put_texture(graphics_, kNames[i], shaders_.pattern(static_cast<ShaderSet::Pattern>(i)), Graphics::kFiltered | Graphics::kRepeated);
    }
}

void Look::put_close(ClosePicture::Matter matter, bool snows) const {
    // How steep and how lively it is, how far its crumbs lie, what is something else in it: grey pebbles in earth, pale lichen on stone, crystals in snow, dark grains in sand.
    // And how much lighter it is than it is drawn, in the lighter qualities and in the full ones
    struct Close { float steep, tone, frays; Colour other; float light, full; };
    constexpr Close kClose[] = {
        {0.85f, 1.10f, 3.5f, {0.98f, 1.06f, 1.16f}, 1.13f, 1.08f}, {0.60f, 0.55f, 0.6f, {1.07f, 1.06f, 0.90f}, 1, 1},
        {0.60f, 0.55f, 0.8f, {1.22f, 1.25f, 1.32f}, 1.06f, 1.02f}, {0.62f, 0.80f, 3.5f, {0.86f, 0.90f, 1.02f}, 1, 1},
    };
    constexpr Colour kFrost{1.05f, 1.07f, 1.10f};  // and in winter on stone, where no lichen may show on the snow
    const bool is_body = matter != ClosePicture::kMatters;
    const float shown = is_body ? shaders_.close_shown() : 0;
    const int picture = shown > 0 ? shaders_.close(matter) : 0;
    put_texture(graphics_, "Grain", picture ? picture : shaders_.pattern(ShaderSet::kGrain), Graphics::kFiltered | Graphics::kRepeated);
    Close close = picture ? kClose[matter] : Close{0, 0, 0, {1, 1, 1}, 1, 1};
    if (picture && snows && matter == ClosePicture::kStone) close.other = kFrost;
    put(graphics_, "CloseBy", {shown, close.steep * ClosePicture::kSteep, close.tone * 2 * ClosePicture::kTone, is_body ? 1 + ((shaders_.have_all() ? close.full : close.light) - 1) * shown : 0.0f});
    put(graphics_, "CloseHue", {close.other.red, close.other.green, close.other.blue, close.frays});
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

void Look::put_lean(bool is_upright) const {
    const TiltedCamera::Way lean = is_upright ? TiltedCamera::Way{0, 0, 1} : frame_.camera.lean();
    put(graphics_, "Lean", {lean.x, lean.y, lean.z});
}

void put_plant_colours(Graphics& graphics, int floor, bool snows, const Season& season, const Tone* tone_there) {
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
    colour_season(season, colours);
    // White blossoms are gone in winter. Their place is that of the snow (Leaves::add_clump).
    for (int i = 0; i < 3 && snows; i++) std::copy(std::begin(kSnowOnLeaves[i]), std::end(kSnowOnLeaves[i]), colours + (kWhiteColours * kColoursOfPlant + i) * 4);
    if (tone_there) {
        // As kPlantVertex does it, whose blossoms keep more of their own colours
        constexpr Family kBlossoms{0.5f, 1.15f, 1}, kOthers{0.65f, 1.15f, 1}, kBlades{1, 1, 1};
        for (int i = 0; i < kPlantColours * kColoursOfPlant; i++) {
            const int plant = i / kColoursOfPlant;
            const bool blooms = plant == kPinkColours || plant == kRedColours || plant == kYellowColours || plant == kVioletColours || plant == kWhiteColours;
            float* const to = colours + i * 4;
            const Colour there = toned(*tone_there, {to[0], to[1], to[2]}, blooms ? kBlossoms : kOthers);
            to[0] = there.red, to[1] = there.green, to[2] = there.blue;
        }
        const Colour cold = toned(*tone_there, {0.24f, 0.63f, 0.36f}, kBlades), warm = toned(*tone_there, {0.67f, 0.90f, 0.36f}, kBlades);
        const float fresh[] = {cold.red, cold.green, cold.blue, warm.red, warm.green, warm.blue};
        put(graphics, "Fresh", fresh);
    }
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
        // Snow lies where moss does: on what is turned up, and first in the furrows.
        constexpr Colour kSnow{0.84f, 0.80f, 0.68f};  // In the shade it gets blue by itself, as moss does.
        const Colour there = snows && like == Matter::kLeaves ? kSnow : toned(tone, colour, like);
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
