#include "view/light_map.h"

#include <algorithm>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr Relief::Pass kReliefs[][2] = {{Relief::kLowerRim, Relief::kLower}, {Relief::kUpperRim, Relief::kUpper}, {Relief::kHigher, Relief::kHigher}, {Relief::kRoof, Relief::kRoof}};
}  // namespace

void LightMap::open(Quality quality) {
    // Leaves and the tiles of roofs need more pixels than the drawn stones.
    density_ = quality == Quality::kFull ? 1.0f : 0.5f;
    fineness_ = quality == Quality::kFull ? 2.0f : 0.5f;
    const Area floor = area(Atlas::kRoof), scenery = area(Atlas::kOverhead);
    canvas_ = graphics_.add_surface(scenery.x + scenery.width, std::max(floor.y + floor.height, scenery.height));
}

// The floors lie two by two, and the two pictures of the scenery beside them.
Area LightMap::area(Atlas::Place place) const {
    const int width = static_cast<int>(Atlas::kWidth * density_), height = static_cast<int>(Atlas::kHeight * density_);
    if (place < Atlas::kScenery) return {place % 2 * width, place / 2 * height, width, height};
    const int finer = static_cast<int>(Atlas::kWidth * fineness_);
    return {2 * width + (place - Atlas::kScenery) * finer, 0, finer, static_cast<int>(Atlas::kHeight * fineness_)};
}

Atlas::Mapping LightMap::cell(Atlas::Place place) const {
    const Area at = area(place);
    const float width = static_cast<float>(graphics_.width(canvas_)), height = static_cast<float>(graphics_.height(canvas_));
    return {{static_cast<float>(at.x) / width, static_cast<float>(at.y) / height, static_cast<float>(at.width) / width, static_cast<float>(at.height) / height}};
}

void LightMap::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

void LightMap::draw(const Atlas& atlas, const Sources& from) {
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    // Beside the floors the light changes nothing, for their soft edges.
    const Area last = area(Atlas::kRoof);
    graphics_.set_view(0, 0, 1, 1, {0, 0, last.x + last.width, last.y + last.height});
    graphics_.clear(0x00606060);
    graphics_.set_blending(false);
    draw_relief(atlas, from);
    draw_scenery(atlas, from);
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void LightMap::use_lamps(const Lamps& lamps) {
    float places[4 * Lamps::kMost], colours[4 * Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lamps.at(i);
        const float place[4] = {lamp.x, lamp.y, lamp.z, 1 / (lamp.reach * lamp.reach)}, colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, lamp.sum()};
        std::copy_n(place, 4, places + 4 * i);
        std::copy_n(colour, 4, colours + 4 * i);
    }
    put(graphics_, "LampAt", places);
    put(graphics_, "LampColour", colours);
    put(graphics_, "KeyFrom", Lighting::kKeyFrom);
    put_texture(graphics_, "Noise", shaders_.noise(), Graphics::kFiltered | Graphics::kRepeated);
}

void LightMap::use_mood(const Mood& mood) {
    put(graphics_, "Ambient", mood.ambient);
    put(graphics_, "Key", mood.key);
    put(graphics_, "Gloss", mood.gloss);
}

void LightMap::draw_relief(const Atlas& atlas, const Sources& from) {
    for (const Atlas::Place place : {Atlas::kFloorBelow, Atlas::kFloorAbove, Atlas::kHigher, Atlas::kRoof}) {
        graphics_.set_view(atlas.x, atlas.y, Atlas::kWidth, Atlas::kHeight, area(place));
        graphics_.set_shader(shaders_[ShaderSet::kReliefLight]);
        use_lamps(from.lighting.lamps());
        put_texture(graphics_, "Shadow", from.shadows.canvas(), Graphics::kFiltered);
        put(graphics_, "Time", static_cast<float>(from.time % 100000));
        const bool shaded = place <= Atlas::kFloorAbove;
        put(graphics_, "Shaded", shaded ? 1 : 0);
        put(graphics_, "ShadowMap", from.shadows.mapping(atlas, place == Atlas::kFloorAbove).numbers);
        // The rims come first, as in the scene.
        for (int turn = shaded ? 0 : 1; turn < 2; turn++) {
            rooms_.each_part(kReliefs[place][turn], atlas.y, atlas.y + Atlas::kHeight, [&](const RoomModel& room, const Relief::Part& part) {
                const Lighting::Room& light = from.lighting.room(room.index);
                const Mood& mood = light.mood;
                const Atlas::Edges edges = atlas.edges(room.left, room.top, room.right, room.bottom, place);
                use_mood(mood);
                put(graphics_, "Edges", edges.part);
                put(graphics_, "Map", edges.map);
                put(graphics_, "Wind", std::min(mood.wind, 1.0f));
                put(graphics_, "Rain", light.rain ? 1 : 0);
                put(graphics_, "Pools", light.open);
                put(graphics_, "Ways", {mood.stones, mood.leaves, mood.clouds, mood.panes});
                put(graphics_, "Panes", {static_cast<float>(room.left), static_cast<float>(room.top) + 62, 0.6f - 0.45f * light.open, mood.water});
                graphics_.draw_mesh(room.relief_mesh, part.first, part.count, from.flat);
            });
        }
    }
}

void LightMap::draw_scenery(const Atlas& atlas, const Sources& from) {
    // A drawing lies up to 88 pixels above the foot of what it shows.
    const double top = atlas.y - 16, bottom = atlas.y + Atlas::kHeight + 88;
    for (const Atlas::Place place : {Atlas::kScenery, Atlas::kOverhead}) {
        for (int group = 0; group < Props::kGroups; group++) {
            for (const RoomModel& room : rooms_.all()) {
                const Props::Range range = room.props.between(static_cast<Props::Group>(group), top, bottom);
                if (!room.shown || range.count == 0) continue;
                graphics_.set_view(atlas.x, atlas.y, Atlas::kWidth, Atlas::kHeight, area(place));
                graphics_.set_shader(shaders_[ShaderSet::kSceneryLight]);
                use_lamps(from.lighting.lamps());
                use_mood(from.lighting.room(room.index).mood);
                from.scenery.use(graphics_, atlas, place);
                put(graphics_, "Overhead", place == Atlas::kOverhead ? 1 : 0);
                graphics_.draw_mesh(room.props_mesh, range.first, range.count, from.flat);
            }
        }
    }
}

}  // namespace beyond
