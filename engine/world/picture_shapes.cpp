#include "world/picture_shapes.h"

#include <algorithm>
#include <utility>

namespace beyond {

namespace {

bool is_solid(const Pixels& picture, int x, int y, int tolerance) {
    if (x < 0 || y < 0 || x >= picture.width || y >= picture.height) return false;
    const size_t place = static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x);
    return picture.rgba[place * 4 + 3] > tolerance;
}

// One bit for each pixel of the box, in the order that CollisionShape wants.
void make_masks(CollisionShape& shape, const ShapeRule& rule, const std::vector<Pixels>& pictures, std::vector<uint8_t>& masks) {
    const int width = shape.right - shape.left + 1, height = shape.bottom - shape.top + 1;
    if (width < 1 || height < 1) return;
    const size_t row_size = static_cast<size_t>(width + 7) / 8, size = row_size * static_cast<size_t>(height);
    shape.mask_count = rule.separate ? static_cast<int>(pictures.size()) : 1;
    masks.assign(size * static_cast<size_t>(shape.mask_count), 0);
    for (size_t i = 0; i < pictures.size(); i++) {
        uint8_t* mask = masks.data() + (rule.separate ? i * size : 0);
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                if (!is_solid(pictures[i], shape.left + x, shape.top + y, rule.tolerance)) continue;
                mask[static_cast<size_t>(y) * row_size + static_cast<size_t>(x) / 8] |= static_cast<uint8_t>(0x80 >> x % 8);
            }
        }
    }
}

}  // namespace

MadeShapes::MadeShapes(Drawing& drawing, SpriteTable& sprites) : drawing_(drawing), sprites_(sprites) {
    sprites.measurer = this;
    sprites.measure = [](void* self, int sprite) { static_cast<MadeShapes*>(self)->measure(sprite); };
}

ShapeRule MadeShapes::rule(int sprite) const {
    const auto found = rules_.find(sprite);
    return found != rules_.end() ? found->second : ShapeRule();
}

void MadeShapes::measure_box(int sprite, const ShapeRule& rule, const std::vector<Pixels>& pictures, CollisionShape& shape) const {
    const Drawing::Sprite& one = *drawing_.find_sprite(sprite);
    if (rule.box_mode == ShapeRule::kFullPicture) {
        shape.left = shape.top = 0;
        shape.right = one.width - 1;
        shape.bottom = one.height - 1;
        return;
    }
    if (rule.box_mode == ShapeRule::kByHand) {
        shape.left = rule.left;
        shape.top = rule.top;
        shape.right = rule.right;
        shape.bottom = rule.bottom;
        return;
    }
    shape.left = one.width;
    shape.top = one.height;
    shape.right = shape.bottom = -1;
    for (const Pixels& picture : pictures) {
        for (int y = 0; y < picture.height; y++) {
            for (int x = 0; x < picture.width; x++) {
                if (!is_solid(picture, x, y, rule.tolerance)) continue;
                shape.left = std::min(shape.left, x);
                shape.top = std::min(shape.top, y);
                shape.right = std::max(shape.right, x);
                shape.bottom = std::max(shape.bottom, y);
            }
        }
    }
    // If nothing is solid, the first pixel is the box (docs/LIBRARY.md, "Sprites, surfaces, shaders").
    if (shape.right < 0) shape.left = shape.top = shape.right = shape.bottom = 0;
}

void MadeShapes::measure(int sprite) {
    const Drawing::Sprite* one = drawing_.find_sprite(sprite);
    const SpriteFacts* known = sprites_.find(sprite);
    if (!one || !known) return;
    const ShapeRule rule = this->rule(sprite);
    std::vector<Pixels> pictures(rule.box_mode == ShapeRule::kAutomatic || rule.precise ? one->pictures.size() : 0);
    for (size_t i = 0; i < pictures.size(); i++) drawing_.read_picture(sprite, static_cast<double>(i), pictures[i]);

    SpriteFacts facts = *known;
    facts.masks.clear();
    facts.shape.masks = nullptr;
    facts.shape.mask_count = 0;
    measure_box(sprite, rule, pictures, facts.shape);
    if (rule.precise) make_masks(facts.shape, rule, pictures, facts.masks);
    facts.measured = true;
    sprites_.set(sprite, std::move(facts));
}

}  // namespace beyond
