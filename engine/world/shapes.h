// Boxes, masks and whether they touch, with exactly the answers of GameMaker's player (docs/WORLD.md, "Boxes" and "Shapes").
//
// Plain data in, plain answers out. Positions are room pixels in 32-bit floats. Angles are degrees against the clock.
// A Body does not own its shape, and a shape does not own the bits of its masks.
#pragma once

#include <cstdint>

#include "data/game.h"

namespace beyond {

// Right and bottom lie just past the box, like bbox_right and bbox_bottom.
struct Box {
    float left = 0, top = 0, right = 0, bottom = 0;
};

// What of a sprite takes part in collisions, in pixels from the upper left corner of its picture.
struct CollisionShape {
    // The box, which may be larger than the picture. Right and bottom are the last pixels inside.
    int left = 0, top = 0, right = -1, bottom = -1;
    int origin_x = 0, origin_y = 0;

    // An active nine-slice: the borders of the picture keep their size when it is stretched. Only then its size counts.
    bool sliced = false;
    int width = 0, height = 0;
    int border_left = 0, border_top = 0, border_right = 0, border_bottom = 0;

    // Masks cover the box, one after the other. A set bit is solid. The highest bit of a byte is the leftmost pixel, and
    // every row begins with a new byte. Without masks the whole box is solid.
    const uint8_t* masks = nullptr;
    int mask_count = 0;
};
CollisionShape shape_of(const Game::Sprite& sprite);

// A shape somewhere in the room.
struct Body {
    const CollisionShape* shape = nullptr;  // Without one the body has no size and touches nothing
    int picture = 0;               // Which mask counts, going round at the last one
    float x = 0, y = 0;
    float xscale = 1, yscale = 1;
    float angle = 0;
    Box box;                       // From box_of, always up to date. Without a shape all four sides are the position
};
Box box_of(const CollisionShape& shape, float x, float y, float xscale, float yscale, float angle);

// Whether two boxes share any space. This settles nearly all questions.
inline bool overlap(const Box& a, const Box& b) {
    return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;
}

// place_meeting and instance_place, for a body that already stands at the place in question.
bool meet_closely(const Body& a, const Body& b);  // For boxes that overlap
inline bool meet(const Body& a, const Body& b) { return overlap(a.box, b.box) && meet_closely(a, b); }

// The questions of the collision_ functions. With `precise` masks count, otherwise only the box.
// position_meeting and instance_position ask for a point, always with masks. A circle is an ellipse from x - r, y - r to
// x + r, y + r.
bool holds_point(const Body& body, float x, float y, bool precise);
bool holds_rectangle(const Body& body, float x1, float y1, float x2, float y2, bool precise);
bool holds_ellipse(const Body& body, float x1, float y1, float x2, float y2, bool precise);
bool holds_line(const Body& body, float x1, float y1, float x2, float y2, bool precise);

// distance_to_object and distance_to_point, 0 when they touch.
float distance(const Box& a, const Box& b);
double distance(const Box& box, double x, double y);

}  // namespace beyond
