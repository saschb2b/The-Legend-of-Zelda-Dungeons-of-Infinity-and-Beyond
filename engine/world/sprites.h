// What the world knows of every sprite: how its pictures go on, how large it is and its shape for collisions.
//
// It begins with the sprites of the game file. Whoever makes, changes or removes a sprite while the game runs says so here, with
// the same number that Drawing gave it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include "data/game.h"
#include "world/shapes.h"

namespace beyond {

struct SpriteFacts {
    bool exists = false;
    int width = 0, height = 0;
    int origin_x = 0, origin_y = 0;
    int pictures = 1;
    float speed = 30;                // of its pictures
    int speed_kind = 0;              // 0: pictures a second, 1: pictures a step
    bool measured = true;            // false: `shape` is not known yet, SpriteTable::measure can tell it
    CollisionShape shape;            // its box, origin and masks, see shape_of
    std::vector<uint8_t> masks;      // only for a sprite whose masks were made while the game runs: then `shape` points in here
};

class SpriteTable {
public:
    explicit SpriteTable(const Game& game);

    // nullptr if it does not exist. The pointer stays good, also when the sprite is changed.
    const SpriteFacts* find(int sprite) const {
        const auto place = static_cast<size_t>(sprite);
        return sprite >= 0 && place < sprites_.size() && sprites_[place].exists ? &sprites_[place] : nullptr;
    }
    // The same for whoever needs its shape, which is measured first if that is still to be done.
    const SpriteFacts* find_measured(int sprite);

    // Makes the sprite with this number or replaces what was known of it. If `facts.masks` holds something, the shape uses that.
    void set(int sprite, SpriteFacts facts);
    void remove(int sprite);
    void set_speed(int sprite, float speed, int speed_kind);

    // The box of a sprite that was made from a surface can only be found in its pixels, which takes a while. So that waits until
    // somebody touches it. `measure` then hands in all facts with the shape by `set`.
    void (*measure)(void* self, int sprite) = nullptr;
    void* measurer = nullptr;

    // Sprites whose size, origin or shape has changed. Bodies empties it and works out the boxes of their instances anew.
    std::vector<int> changed;

private:
    friend struct WholeState;
    std::deque<SpriteFacts> sprites_;  // a deque does not move them when it grows
};

}  // namespace beyond
