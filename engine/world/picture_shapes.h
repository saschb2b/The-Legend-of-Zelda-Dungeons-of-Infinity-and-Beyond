// The shapes for collisions of sprites that were made while the game runs.
//
// The box of such a sprite can only be found in its pixels, and reading them back waits for the graphics processor. The game makes
// about a hundred sprites for each floor that never touch anything. So a shape is measured when somebody asks for it: the world
// with SpriteTable::find_measured, or a script.
#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "draw/drawing.h"
#include "world/sprites.h"

namespace beyond {

// What sprite_collision_mask says about a sprite. Without it a sprite has the box around its pictures.
struct ShapeRule {
    // GameMaker's numbers. The box holds every pixel with more alpha than `tolerance` in any of the pictures, or it is the whole
    // picture, or it was given.
    enum BoxMode { kAutomatic = 0, kFullPicture = 1, kByHand = 2 };
    int box_mode = kAutomatic;
    int left = 0, top = 0, right = 0, bottom = 0;  // the box that was given, in pixels. Right and bottom are the last ones inside
    bool precise = false;                          // only those pixels are solid, not the whole box
    bool separate = false;                         // each picture has a mask of its own, otherwise all of them together have one
    int tolerance = 0;                             // 0 to 255
};

class MadeShapes {
public:
    // Answers SpriteTable::measure from now on. Both have to stay.
    MadeShapes(Drawing& drawing, SpriteTable& sprites);
    MadeShapes(const MadeShapes&) = delete;
    MadeShapes& operator=(const MadeShapes&) = delete;

    // To be called before the facts of the sprite are handed to the table with `measured` false.
    void set_rule(int sprite, const ShapeRule& rule) { rules_[sprite] = rule; }
    ShapeRule rule(int sprite) const;
    void forget(int sprite) { rules_.erase(sprite); }

private:
    void measure(int sprite);
    void measure_box(int sprite, const ShapeRule& rule, const std::vector<Pixels>& pictures, CollisionShape& shape) const;

    Drawing& drawing_;
    SpriteTable& sprites_;
    std::unordered_map<int, ShapeRule> rules_;  // only of sprites for which there is one
};

}  // namespace beyond
