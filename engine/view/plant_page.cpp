#include "view/plant_page.h"

#include <cmath>

#include "view/hedges.h"
#include "view/plants.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {
// The light in the pictures: that of a clear day, and only so much of it that nothing gets too bright for its canvas.
constexpr float kAround = 0.62f, kMain = 0.55f, kExposure = 0.70f;
constexpr float kStored = kExposure * 0.8f;  // the shader keeps some room above white (shaders.h)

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
    put(graphics_, "KeyShine", frame.lighting.sun().shine);
    put(graphics_, "Wet", {wet_, static_cast<float>(sight_.cosine), static_cast<float>(sight_.sine)});
    put(graphics_, "Ambient", {kAround, kAround, kAround});
    put(graphics_, "Key", {kMain, kMain, kMain});
    put(graphics_, "Strength", {kExposure, 0, 1});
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
}

}  // namespace beyond
