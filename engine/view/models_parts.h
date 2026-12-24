// What the models of several kinds of dungeon have in common (models.h), each in the tones of its own drawing.
#pragma once

#include "view/modeller.h"

namespace beyond {

// A chair with a high back that ends in points, and what is on that back.
struct ThroneTones {
    Modeller::Paint frame, edge, dark, back, seat, seam, gem;
};
void add_throne(Modeller& to, const ThroneTones& tones, void (*add_back)(Modeller& back, const ThroneTones& tones));

// A round basin on its plate, held by four ribs, with three gems on its belly
void add_basin(Modeller& to, Matter::Kind stone);

// A block of polished stone with a slab on it, that shows a gem in an arch to the south. What lies on it is at this height.
constexpr double kPedestalHigh = 11;
void add_pedestal(Modeller& to);

// A heavy table with carved boards
void add_carved_table(Modeller& to);

// A skull, seen from the front: as wide as `size` to both sides
struct SkullTones {
    Modeller::Paint bone, shade, dark;
};
void add_skull(Modeller to, const Vector& at, double size, const SkullTones& tones);
// A bone from one place to another, with its two knobs at each end
void add_bone(Modeller& to, const Vector& from, const Vector& until, double thick, const Modeller::Paint& paint);
// A large one between ribs, on a slab
void add_skull_slab(Modeller& to);

// A cloth with three points on a golden rod
void add_banner(Modeller& to);

// Glossy drops that run down a wall, twice the same beside each other
void add_drops(Modeller& to);

// One sees a wall from above. So a face that looks out of it is turned up to the viewer in this space, which begins there.
Modeller looking_up(const Modeller& to, const Vector& from);

// The same outline on the other side of a line, again as the hands of a clock go
Outline flipped(const Outline& outline, double line);

// A square stone on which a figure stands, as high as this
constexpr double kPlinthHigh = 3;
void add_plinth(Modeller& to, const Modeller::Paint& stone, const Modeller::Paint& edge);

}  // namespace beyond
