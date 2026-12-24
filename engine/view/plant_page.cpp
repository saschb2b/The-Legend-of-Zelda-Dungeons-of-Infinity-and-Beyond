#include "view/plant_page.h"

#include <cmath>
#include <iterator>

#include "view/hedges.h"
#include "view/plants.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {
// The light in the pictures: that of a clear day, and only so much of it that nothing gets too bright for its canvas.
constexpr float kAround = 0.62f, kMain = 0.55f, kExposure = 0.70f;
constexpr float kStored = kExposure * 0.8f;  // the shader keeps some room above white (shaders.h)
constexpr float kThroughDry = 1.4f;          // so much more light comes through leaves that are not wet

// The green of the grass in the pictures of the meadow, and what makes the coldest and the warmest blades of it, fresh and dry ones
// (kMeadowShape has their colours).
constexpr Colour kGrass{0.40f, 0.70f, 0.32f};
constexpr Colour kHues[] = {{0.55f, 0.83f, 1.06f}, {1.45f, 1.17f, 0.94f}, {1.75f, 0.87f, 0.98f}, {1.72f, 1.02f, 1.10f}};

int pixels(int side, float density) { return static_cast<int>(std::lround(static_cast<float>(side) * density)); }
}  // namespace

void PlantPage::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

void PlantPage::draw(const Frame& frame) {
    const float wet = frame.lighting.wet();
    if (canvas_ && frame.density.across == density_.across && frame.density.down == density_.down && wet == wet_ && frame.floor == floor_) return;
    close();
    density_ = frame.density;
    wet_ = wet;
    floor_ = frame.floor;
    canvas_ = graphics_.add_surface(pixels(kWidth, density_.across), pixels(kHeight, density_.down));
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.set_blend_factors(2, 6, 2, 6);
    graphics_.set_shader(shaders_[ShaderSet::kSingleLeaves]);
    const Look look(graphics_, shaders_, frame);
    const Tone tone = tone_of(floor_);
    look.put_plants();
    look.put_tone(tone);
    put(graphics_, "Canvas", {0, 0, density_.across, density_.down});
    put(graphics_, "Night", {0, 0, 0, 0});
    put(graphics_, "KeyFrom", Lighting::kDay.from);
    put(graphics_, "KeyShine", Lighting::sun_on(floor_, wet > 0).shine);
    put(graphics_, "Wet", {wet_, static_cast<float>(sight_.cosine), static_cast<float>(sight_.sine)});
    put(graphics_, "Ambient", {kAround, kAround, kAround});
    put(graphics_, "Key", {kMain, kMain, kMain});
    // What is wet shines in another way.
    const Mood mood = mood_of(floor_);
    const float sun = 0.30f * mood.key.red + 0.59f * mood.key.green + 0.11f * mood.key.blue;
    put(graphics_, "Strength", {wet > 0 ? kExposure : kExposure * kThroughDry, sun * (0.35f + mood.gloss) * (1 - wet), 1});
    bool drawn[kPlantPictures] = {};
    for (const Tree& tree : all_trees(floor_)) {
        // Some of them have the same tub.
        const bool foot = !drawn[tree.foot], crown = !drawn[tree.picture];
        for (int variant = 0; variant < kPlantCells[tree.picture].variants; variant++) {
            const Plant plant = grow_tree(tree, variant, sight_);
            if (foot && variant < kPlantCells[tree.foot].variants) draw_plant(plant.foot, tree.foot, variant, tree);
            if (crown) draw_plant(plant.crown, tree.picture, variant, tree);
        }
        drawn[tree.picture] = true;
        drawn[tree.foot] = drawn[tree.foot] || tree.trunk > 0 || tree.tub > 0;
    }
    for (int number = 0; number < kPlantCells[kHedgePicture].variants; number++) draw_plant(grow_hedge_picture(number), kHedgePicture, number, {});
    graphics_.set_shader(shaders_[ShaderSet::kSingleBlades]);
    look.put_tone(tone);
    draw_meadow();
    graphics_.set_shader(-1);
    graphics_.reset_target();
}

void PlantPage::draw_plant(const std::vector<Corner>& corners, PlantPicture picture, int variant, const Tree& tree) {
    if (corners.empty()) return;
    const PlantCell& cell = kPlantCells[picture];
    graphics_.set_view(static_cast<float>(tree.middle - cell.width / 2.0), static_cast<float>(-tree.above(picture)), static_cast<float>(cell.width),
                       static_cast<float>(cell.height),
                       {pixels(cell.left + variant * cell.width, density_.across), pixels(cell.top, density_.down), pixels(cell.width, density_.across),
                        pixels(cell.height, density_.down)});
    // As the camera sees it
    const float cosine = static_cast<float>(sight_.cosine), sine = static_cast<float>(sight_.sine);
    graphics_.set_matrix(Graphics::kWorld, {{1, 0, 0, 0, 0, cosine, 0, 0, 0, -sine, 0, 0, 0, 0, 0, 1}});
    const size_t quads = corners.size() / 4;
    const int mesh = graphics_.add_mesh(corners.data(), quads);
    graphics_.draw_mesh(mesh, 0, static_cast<uint32_t>(quads), graphics_.plain().texture);
    graphics_.remove_block(mesh);
}

void PlantPage::draw_meadow() {
    using Pictures = MeadowPictures;
    std::vector<Corner> corners;
    for (int number = 0; number < Pictures::kCount; number++) {
        MeadowCard card = Pictures::card(number);
        card.x = (number % Pictures::kInRow + 0.5) * Pictures::kWidth;
        card.y = kPlantCanvasBottom + (number / Pictures::kInRow + 1) * Pictures::kHeight - Pictures::kBeside;
        card.add_to(corners);
    }
    graphics_.set_view(0, 0, kWidth, kHeight, {0, 0, pixels(kWidth, density_.across), pixels(kHeight, density_.down)});
    graphics_.set_matrix(Graphics::kWorld, {});
    put(graphics_, "Canvas", {0, 0, density_.across, density_.down});
    put(graphics_, "Size", {Pictures::kWidth - 2 * static_cast<float>(Pictures::kBeside), Pictures::kHeight - 2 * static_cast<float>(Pictures::kBeside)});
    const int mesh = graphics_.add_mesh(corners.data(), Pictures::kCount);
    constexpr uint32_t kDry = Pictures::kCount - Pictures::kFlowers;
    put(graphics_, "Rain", 0.0f);
    graphics_.draw_mesh(mesh, 0, kDry, graphics_.plain().texture);
    put(graphics_, "Rain", 1.0f);
    graphics_.draw_mesh(mesh, kDry, Pictures::kFlowers, graphics_.plain().texture);
    graphics_.remove_block(mesh);
}

void PlantPage::put_cells() const {
    float cells[4 * kPlantPictures];
    float* to = cells;
    for (const PlantCell& cell : kPlantCells) {
        *to++ = static_cast<float>(cell.left) / kWidth;
        *to++ = static_cast<float>(cell.top) / kHeight;
        *to++ = static_cast<float>(cell.width) / kWidth;
        *to++ = static_cast<float>(cell.height) / kHeight;
    }
    put(graphics_, "Cells", cells);
    using Pictures = MeadowPictures;
    constexpr float kBeside = static_cast<float>(Pictures::kBeside);
    const float cards[8] = {kBeside / kWidth, (kPlantCanvasBottom + kBeside) / kHeight, 1.0f * Pictures::kWidth / kWidth, 1.0f * Pictures::kHeight / kHeight,
                            (Pictures::kWidth - 2 * kBeside) / kWidth, (Pictures::kHeight - 2 * kBeside) / kHeight, Pictures::kInRow, Pictures::kFlowers};
    put(graphics_, "Cards", cards);
    const float (&from)[3] = Lighting::kDay.from;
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
