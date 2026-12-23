#include "world/sprites.h"

#include <utility>

namespace beyond {

SpriteTable::SpriteTable(const Game& game) {
    for (const Game::Sprite& sprite : game.sprites) {
        SpriteFacts& facts = sprites_.emplace_back();
        facts.exists = true;
        facts.width = sprite.width, facts.height = sprite.height;
        facts.origin_x = sprite.origin_x, facts.origin_y = sprite.origin_y;
        facts.pictures = static_cast<int>(sprite.pictures.size());
        facts.speed = sprite.speed;
        facts.speed_kind = sprite.speed_kind;
        facts.shape = shape_of(sprite);
    }
}

const SpriteFacts* SpriteTable::find_measured(int sprite) {
    const SpriteFacts* const facts = find(sprite);
    if (!facts || facts->measured || !measure) return facts;
    measure(measurer, sprite);
    return find(sprite);
}

void SpriteTable::set(int sprite, SpriteFacts facts) {
    if (sprite < 0) return;
    const size_t place = static_cast<size_t>(sprite);
    if (place >= sprites_.size()) sprites_.resize(place + 1);
    else if (sprites_[place].measured) changed.push_back(sprite);  // else nobody can have used its shape yet
    SpriteFacts& known = sprites_[place];
    known = std::move(facts);
    known.exists = true;
    // Moving a vector does not move its content, so the shape can point into it from now on.
    if (!known.masks.empty()) known.shape.masks = known.masks.data();
}

void SpriteTable::remove(int sprite) {
    if (!find(sprite)) return;
    sprites_[static_cast<size_t>(sprite)] = {};
    changed.push_back(sprite);
}

void SpriteTable::set_speed(int sprite, float speed, int speed_kind) {
    if (!find(sprite)) return;
    sprites_[static_cast<size_t>(sprite)].speed = speed;
    sprites_[static_cast<size_t>(sprite)].speed_kind = speed_kind;
}

}  // namespace beyond
