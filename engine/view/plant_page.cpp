#include "view/plant_page.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/forest_trees.h"
#include "view/hedges.h"
#include "view/plants.h"
#include "view/shader_tools.h"
#include "view/wood_stock.h"

namespace beyond {

namespace {
// The light in the pictures: that of a clear day, and only so much of it that nothing gets too bright for its canvas.
constexpr float kAround = 0.62f, kMain = 0.55f, kExposure = 0.70f;
constexpr float kStored = kExposure * 0.8f;  // the shader keeps some room above white (shaders.h)
constexpr float kStormy[3] = {-0.55f, 0.22f, 0.806f};  // where the main light comes from in the storm
const float (&light_of(float wet))[3] { return wet > 0 ? kStormy : Lighting::kDay.from; }

// The green of the grass in the pictures of the meadow, and what makes the coldest and the warmest blades of it, fresh and dry ones
// (kMeadowShape has their colours).
constexpr Colour kGrass{0.40f, 0.70f, 0.32f};
constexpr Colour kHues[] = {{0.55f, 0.83f, 1.06f}, {1.45f, 1.17f, 0.94f}, {1.75f, 0.87f, 0.98f}, {1.72f, 1.02f, 1.10f}};

// Leaves that are not wet: how much more light comes through them, and how much of its gleam a level one would have, because they hang. The pictures of hedges and
// of overgrown roofs show a dark part of these, and roofs fall away from the light.
struct Dry {
    float through, gleams;
};
constexpr Dry kDryTree{1.4f, 0.60f}, kDryHedge{1.5f, 0.60f}, kDryRoof{1.6f, 0.36f};
// What shines on a dry leaf that lies level. The scene multiplies a picture with its own light, which is far more than that in the picture. But a gleam is light
// already, so it has to be weaker here by as much, or the leaves get pale.
Colour gleam_in(const Mood& mood) {
    const float up = Lighting::kDay.from[2];
    const Colour level = mood.ambient + mood.key * up;
    const float most = std::max({level.red, level.green, level.blue});
    const float lighter = mood.exposure / (1 + 0.72f * std::max(most - 1, 0.0f)) / ((kAround + kMain * up) * kStored);  // as limited() in shaders.h
    return Colour{mood.key.red / level.red, mood.key.green / level.green, mood.key.blue / level.blue} * ((0.35f + mood.gloss) / lighter);
}

int pixels(int side, float density) { return static_cast<int>(std::lround(static_cast<float>(side) * density)); }

// Smaller copies need sides that are powers of two.
Density far_density(int rows, int floor) {
    constexpr int kLarge = 700;
    const float side = rows > kLarge ? 2048 : 1024;
    return {side / PlantPage::kWidth, side / static_cast<float>(PlantPage::height(floor))};
}
}  // namespace

void PlantPage::begin() {
    // One that was painted for this picture stays until it is sent, or the canvas would have to be entered once more.
    const auto old = std::partition(drawn_.begin(), drawn_.end(), [&](int mesh) { return graphics_.is_waiting(mesh); });
    std::for_each(old, drawn_.end(), [&](int mesh) { graphics_.remove_block(mesh); });
    drawn_.erase(old, drawn_.end());
}

void PlantPage::close() {
    for (const int mesh : drawn_) graphics_.remove_block(mesh);
    drawn_.clear();
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
    floor_ = -1;
    parts_.clear();
    has_meadow_ = false;
}

void PlantPage::draw_for(const Kind& kind) {
    const Density density = sight_.is_low() ? far_density(kind.rows, kind.floor) : kind.density;
    const bool is_lost = canvas_ && graphics_.is_blank(canvas_);  // whoever makes the canvas draws on it at once
    if (!is_lost && density.across == density_.across && density.down == density_.down && kind.wet == wet_ && kind.floor == floor_ && kind.snows == snows_ && kind.season == season_) return;
    close();
    density_ = density;
    wet_ = kind.wet;
    floor_ = kind.floor;
    snows_ = kind.snows;
    season_ = kind.season;
    list_parts();
}

bool PlantPage::lacks(PlantSet wanted) const {
    return ((wanted & kMeadowPlants) && !has_meadow_) || std::any_of(parts_.begin(), parts_.end(), [&](const Part& part) { return part.pictures() & wanted; });
}

bool PlantPage::prepare(PlantSet wanted) {
    if (!lacks(wanted)) return false;
    const auto next = std::find_if(parts_.rbegin(), parts_.rend(), [&](const Part& part) { return part.pictures() & wanted; });
    if (next != parts_.rend() && next->has_foot && next->tree.trunk > 0 && WoodStock::all().grow(next->wood, sight_of(next->tree))) return true;
    const Graphics::Settings before = graphics_.settings();
    const bool is_new = !canvas_;
    if (is_new) canvas_ = graphics_.add_surface(pixels(kWidth, density_.across), pixels(height(floor_), density_.down));
    graphics_.set_target(canvas_);
    if (is_new) graphics_.clear(0);
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 2, 6);
    if (next == parts_.rend()) {
        draw_meadow();
        has_meadow_ = true;
    } else {
        draw_part(*next);
        parts_.erase(std::next(next).base());
    }
    graphics_.set_shader(-1);
    graphics_.reset_target();
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_settings(before);
    if (sight_.is_low() && !lacks(kAllPlants)) graphics_.add_smaller(canvas_);
    return true;
}

void PlantPage::list_parts() {
    bool drawn[kPlantPictures] = {};
    for (Tree tree : all_trees(floor_)) {
        tree.snows = snows_;
        tree.season = season_;
        const bool foot = tree.has_foot() && !drawn[tree.foot], crown = !drawn[tree.picture];
        for (int variant = 0; variant < kTreeVariants; variant++) {
            const bool has_foot = foot && variant < kPlantCells[tree.foot].variants, has_crown = crown && variant < kPlantCells[tree.picture].variants;
            if (has_foot || has_crown) parts_.push_back({tree, variant, has_foot, has_crown, has_foot ? trunk_on_picture(tree, variant) : variant});
        }
        drawn[tree.picture] = true;
        drawn[tree.foot] = drawn[tree.foot] || foot;
    }
    Tree hedge;
    hedge.picture = kHedgePicture;
    for (int number = 0; number < kPlantCells[kHedgePicture].variants; number++) parts_.push_back({hedge, number, false, true, 0});
    std::reverse(parts_.begin(), parts_.end());
}

void PlantPage::draw_part(const Part& part) {
    const PlantSight sight = sight_of(part.tree);
    graphics_.set_shader(shaders_[ShaderSet::kSingleLeaves]);
    put_plant_colours(graphics_, floor_, snows_, season_);
    put_texture(graphics_, "Bark", shaders_.pattern(ShaderSet::kBark), Graphics::kFiltered | Graphics::kRepeated);
    put_tone(graphics_, tone_of(floor_));
    put(graphics_, "Canvas", {0, 0, density_.across, density_.down});
    put(graphics_, "Night", {0, 0, 0, 0});
    put(graphics_, "KeyFrom", light_of(wet_));
    put(graphics_, "KeyBack", 0);  // that comes with the light of the room
    put(graphics_, "KeyShine", (sight_.is_low() ? Lighting::moon(true) : Lighting::sun_on(floor_, wet_ > 0)).shine);
    put(graphics_, "Wet", {wet_, static_cast<float>(sight.cosine), static_cast<float>(sight.sine)});
    put(graphics_, "Ambient", {kAround, kAround, kAround});
    put(graphics_, "Dusk", {1, 1, 1});
    put(graphics_, "Key", {kMain, kMain, kMain});
    const bool is_hedge = part.tree.picture == kHedgePicture;
    const Dry& dry = !is_hedge ? kDryTree : shows_vine(part.variant) ? kDryRoof : kDryHedge;
    put(graphics_, "Strength", {kExposure * (wet_ > 0 ? 1 : dry.through), 0, 1, 0});
    // What is wet shines in another way.
    put(graphics_, "Gleam", gleam_in(snows_ ? mood_of_the_winter() : mood_of(floor_)) * ((1 - wet_) * dry.gleams));
    if (is_hedge) return draw_plant(grow_hedge_picture(part.variant, snows_, season_), kHedgePicture, part.variant, {});
    const Plant plant = grow_tree(part.tree, part.variant, sight, part.wood);
    if (part.has_foot) draw_plant(plant.foot, part.tree.foot, part.variant, part.tree);
    if (part.has_crown) draw_plant(plant.crown, part.tree.picture, part.variant, part.tree);
}

void PlantPage::draw_plant(const std::vector<Corner>& corners, PlantPicture picture, int variant, const Tree& tree) {
    if (corners.empty()) return;
    const PlantCell& cell = kPlantCells[picture];
    const PlantSight sight = sight_of(tree);
    graphics_.set_view(static_cast<float>(tree.middle - cell.width / 2.0), static_cast<float>(-above_middle(tree, picture, sight)), static_cast<float>(cell.width),
                       static_cast<float>(cell.height),
                       {pixels(cell.left + variant * cell.width, density_.across), pixels(cell.top, density_.down), pixels(cell.width, density_.across),
                        pixels(cell.height, density_.down)});
    // As the camera sees it
    const float cosine = static_cast<float>(sight.cosine), sine = static_cast<float>(sight.sine);
    graphics_.set_matrix(Graphics::kWorld, {{1, 0, 0, 0, 0, cosine, 0, 0, 0, -sine, 0, 0, 0, 0, 0, 1}});
    const size_t quads = corners.size() / 4;
    const int mesh = graphics_.add_mesh(corners.data(), quads);
    graphics_.draw_mesh(mesh, 0, static_cast<uint32_t>(quads), graphics_.plain().texture);
    drawn_.push_back(mesh);
}

void PlantPage::draw_meadow() {
    using Pictures = MeadowPictures;
    graphics_.set_shader(shaders_[ShaderSet::kSingleBlades]);
    put_tone(graphics_, tone_of(floor_));
    std::vector<Corner> corners;
    for (int number = 0; number < Pictures::kCount; number++) {
        MeadowCard card = Pictures::card(number);
        card.x = (number % Pictures::kInRow + 0.5) * Pictures::kWidth;
        card.y = kPlantCanvasBottom + (number / Pictures::kInRow + 1) * Pictures::kHeight - Pictures::kBeside;
        card.add_to(corners);
    }
    graphics_.set_view(0, 0, kWidth, static_cast<float>(height(floor_)), {0, 0, pixels(kWidth, density_.across), pixels(height(floor_), density_.down)});
    graphics_.set_matrix(Graphics::kWorld, {});
    put(graphics_, "Canvas", {0, 0, density_.across, density_.down});
    put(graphics_, "Size", {Pictures::kWidth - 2 * static_cast<float>(Pictures::kBeside), Pictures::kHeight - 2 * static_cast<float>(Pictures::kBeside)});
    const int mesh = graphics_.add_mesh(corners.data(), Pictures::kCount);
    constexpr uint32_t kOfSeason = Pictures::kWet + Pictures::kFlowers;
    put(graphics_, "Rain", 0.0f);
    graphics_.draw_mesh(mesh, 0, Pictures::kWet, graphics_.plain().texture);
    graphics_.draw_mesh(mesh, kOfSeason, Pictures::kCount - kOfSeason, graphics_.plain().texture);
    put(graphics_, "Rain", 1.0f);
    graphics_.draw_mesh(mesh, Pictures::kWet, Pictures::kFlowers, graphics_.plain().texture);
    drawn_.push_back(mesh);
}

void PlantPage::put_cells() const {
    const float tall = static_cast<float>(height(floor_));
    float cells[4 * kPlantPictures];
    float* to = cells;
    for (const PlantCell& cell : kPlantCells) {
        *to++ = static_cast<float>(cell.left) / kWidth;
        *to++ = static_cast<float>(cell.top) / tall;
        *to++ = static_cast<float>(cell.width) / kWidth;
        *to++ = static_cast<float>(cell.height) / tall;
    }
    put(graphics_, "Cells", cells);
    using Pictures = MeadowPictures;
    constexpr float kBeside = static_cast<float>(Pictures::kBeside);
    const float cards[8] = {kBeside / kWidth, (kPlantCanvasBottom + kBeside) / tall, 1.0f * Pictures::kWidth / kWidth, 1.0f * Pictures::kHeight / tall,
                            (Pictures::kWidth - 2 * kBeside) / kWidth, (Pictures::kHeight - 2 * kBeside) / tall, Pictures::kInRow, Pictures::kFlowers};
    put(graphics_, "Cards", cards);
    const float (&from)[3] = light_of(wet_);
    constexpr float kKnown = kMain * kStored;
    put(graphics_, "Drawn", {from[0] * kKnown, from[1] * kKnown, from[2] * kKnown, kAround * kStored});
    // The pictures have the colours of their area, and so has every blade.
    const Tone tone = tone_of(floor_);
    const Colour green = toned(tone, kGrass);
    float hues[3 * std::size(kHues)], *hue = hues;
    for (const Colour& other : kHues) {
        const Colour blade = toned(tone, {kGrass.red * other.red, kGrass.green * other.green, kGrass.blue * other.blue});
        *hue++ = blade.red / green.red;
        *hue++ = blade.green / green.green;
        *hue++ = blade.blue / green.blue;
    }
    put(graphics_, "Hues", hues);
}

}  // namespace beyond
