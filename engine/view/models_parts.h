// What the models of several kinds of dungeon have in common (models.h), each in the tones of its own drawing.
#pragma once

#include "view/modeller.h"

namespace beyond {

// The design of furniture is the game's: silhouette, colours and ornament are where its drawing has them, and the body, the material and the
// wear are this view's. So some of it is built on the drawing itself. That stands on its lowest row, leans back until it faces the viewer, and
// x and y are its pixels there while z comes out of it. From here a body has just the shape that was drawn.
Modeller as_drawn(const Modeller& to);
// The same for a figure. An eye that goes around it (AllAround) would see that it leans back like a deck chair, so for that it stands upright, on this line of
// the floor, and the first row of its drawing is so high.
Modeller as_statue(const Modeller& to, double stands = 19, double high = 32);
// The back of a chair, which has a seat before it, and how far such a panel goes back: below one that leans it has to fill the room, but one that stands is thin.
constexpr double kPanelStands = 15, kPanelHigh = 29.6;
double panel_back();
// The other side of what is built like a drawing, for the same eye: x goes to the left there, y down as before, and z out of its back.
Modeller other_side(const Modeller& of);
// What fills the room below a figure that leans back. One that stands has a back instead (models_backs.h).
void add_under(Modeller& to, const Modeller::Level& foot, const Modeller::Level& top, double round, const Modeller::Paint& paint);
// For what lies level at a height: on which line of the floor it is seen where the drawing has a row.
double drawn_line(double row, double height);
// A line that is carved into a flat top at this height: dark, and light where its near edge catches the lamp
void add_groove(Modeller& to, const std::vector<Dot>& dots, double z, double wide, const Modeller::Paint& dark, const Modeller::Paint& light);
// The left one of two that are the same on both sides of a drawing, and the other one with it
void add_two_rods(Modeller& to, std::initializer_list<Modeller::Knot> left, const Modeller::Paint& paint);
void add_two_plates(Modeller& to, const Outline& left, const Dot& middle, double from, double until, double round, const Modeller::Paint& paint, double bulge = 0);
void add_two_balls(Modeller& to, const Vector& left, const Vector& size, const Modeller::Paint& paint);
// What is turned around a line that goes to the east or to the west, from its beginning on. Each ring is so far along it.
void add_level_turned(Modeller& to, const Vector& from, bool is_east, const std::vector<Modeller::Ring>& rings, const Modeller::Paint& paint);

// A chair of gold with an eight-sided seat between two arms. Its back is what the kinds differ in.
struct ThroneTones {
    Modeller::Paint pale, gold, olive, dark;     // from its edges to its hollows
    Modeller::Paint cloth, fold, deep;           // cushions, what is stitched on them, and the shade around them
};
void add_throne(Modeller& to, const ThroneTones& tones, void (*add_back)(Modeller& back, const ThroneTones& tones));

// A bowl with a broad rim on a square plate. A collar with three gems lies around it, and four horns hold it.
struct BasinTones {
    Modeller::Paint plate, edge, corner;         // of the plate
    Modeller::Paint bowl, rim, hollow, depth;    // the hollow is what one sees of its inside, and the depth its ground
    Modeller::Paint setting, gem, gleam;
};
void add_basin(Modeller& to, const BasinTones& tones);
void add_basin(Modeller& to);  // of the dungeons: polished stone
void add_temple_basin(Modeller& to);  // blue stones in silver

// The same gate post in mossy stone and in blue glaze.
struct BallPostTones {
    Modeller::Paint shade, foot, neck, edge, ball, shine;
};
void add_ball_pillar(Modeller& to, const BallPostTones& tones, bool fills_floor = false, bool snows = false);

// Sheet iron folded over a pair of broad feet. The shorter plate has an anvil behind it.
struct IronTones {
    Modeller::Paint plate, rim, corner, foot;
};
void add_iron_plate(Modeller& to, double back, double front, const IronTones& tones);

// A boulder with a worn, knotty face: pale veins go around each of its knots.
struct BoulderTones {
    Modeller::Paint vein, light, mid, dark;      // the veins, the knots inside of them, what is around those, and its pits
    bool plated = false;  // the seven raised plates of the village stone
};
void add_boulder(Modeller& to, const BoulderTones& tones);

// A tablet of stone in its frame, with the pattern of dots that all of them have, and a gem in its front. What lies on it is at this height.
constexpr double kPedestalHigh = 11;
void add_pedestal(Modeller& to);
void add_ruins_pedestal(Modeller& to);

// A chest of four boards with waves carved into them
struct TableTones {
    Modeller::Paint wood, groove, light, dark;   // the boards, what is carved, their worn edges, and what is below them
};
void add_carved_table(Modeller& to, const TableTones& tones);
void add_carved_table(Modeller& to);  // of the dungeons
// Two heavy planks on a frame, held by four pegs as thick as an arm, over a lower board. The top is `wood`, and the pegs are `light`.
void add_bench(Modeller& to, const TableTones& tones);

// The basin in the caves of the fairies
void add_fairy_basin(Modeller& to);
// The statue in it, in the same space. Its foot goes down two below the water.
void add_fairy_statue(Modeller& to, double water = 5);

// A skull, seen from the front: as wide as `size` to both sides
struct SkullTones {
    Modeller::Paint bone, shade, dark;
    bool is_calm = false;  // it does not frown, and its eyes are large
};
void add_skull(Modeller to, const Vector& at, double size, const SkullTones& tones);
// A bone from one place to another, with its two knobs at each end
void add_bone(Modeller& to, const Vector& from, const Vector& until, double thick, const Modeller::Paint& paint);
// A large one with long ribs beside it, carved out of a block
void add_skull_slab(Modeller& to);

// A cloth with three points on a golden rod
void add_banner(Modeller& to);

// One sees a wall from above. So a face that looks out of it is turned up to the viewer in this space, which begins there.
Modeller looking_up(const Modeller& to, const Vector& from);

// The same outline on the other side of a line, again as the hands of a clock go
Outline flipped(const Outline& outline, double line);

// A square stone with a pale edge on which a figure stands, as high as this
constexpr double kPlinthHigh = 3;
void add_plinth(Modeller& to, const Modeller::Paint& stone, const Modeller::Paint& edge);

}  // namespace beyond
