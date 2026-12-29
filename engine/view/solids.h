// Bodies for flat pictures. The game draws a table as seen from above: its top, and below that its front. Here the top becomes level,
// the front upright, and both get sides. Pots and barrels become round.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/matter.h"

namespace beyond {

constexpr double kSolidRise = 1.65;  // height of a front for every pixel of its picture, as the camera looks down on it
constexpr double kSolidTallest = 40;
constexpr double kTowardsY = 0.559, kTowardsZ = 0.829;  // the way to the camera

// What the corners of all bodies carry, those of scenery and those of things. Red and green are the normal: in the room for boxes, in the
// plane of its picture for what stands like a card. Blue is the light from above, for a card the height over its foot, which is where the
// corner itself lies. Alpha is the matter and these:
enum BodyFlag : uint8_t {
    kIsCard = 32,
    kSways = 64,     // a card in the wind
    kLies = 64,      // everything else: so low that it lies in the shadows on its floor and throws none
    kBeats = 64,     // and in an upper storey, where nothing but water is low: it glows, or something beside it does (storey_glow.h)
    kFadingRoot = 64, // of roots: they go out of sight, and one sees what is behind them (dissolve in corner_light.h)
    kFlames = 128,    // of a lamp: they shine
    kRuns = 128,      // of what shines everywhere: it is a screen that runs, the brightest of all
    kIsLarge = 128,   // of leaves: a crown of a whole tree
    kGrownUp = 128,   // of wood in one colour: its grain runs up and down, or from north to south
    kShingled = 128,  // of a roof: it has shingles of wood instead of tiles
    kMossy = 128,     // of stone in one colour: it is old, and moss grows on it
    kBeaten = 128,    // of gold in one colour: it is a sheet over something else, and shows a light as yellow as itself
    kGlobe = 128,     // of crystal in one colour: a ball of it, deep as glass, in which light gathers
    kJewel = 192,     // and that with kLies: a stone high on a wall, which looks at the room and not up. It is round, and shows one light above its middle
    kGleams = 128,    // of a shade: it is soft light instead, in the colour of its pixel. With kLies it is there in dark rooms, too
    kSteady = 128,    // of what glows in an upper storey, together with kBeats: its corners say how bright it is, but it does not beat
};

struct Solid {
    enum Body : uint8_t {
        kCard,   // upright and facing the camera, like a sprite
        kBall,   // the same, but round: `front` is how far its middle comes forward
        kBox,    // a level top over an upright front
        kRound,  // the same with a round top
        kFlat,   // level on the floor
    };
    Body body = kCard;
    Matter::Kind matter = Matter::kStone;
    uint8_t left = 0, right = 0;  // columns of the picture
    uint8_t back = 0, top = 0;    // the rows between these stand upright at the far edge
    uint8_t front = 0, foot = 0;  // those down to `front` are level, those down to `foot` upright at the near edge
    uint8_t on = 0;               // 1 for what stands on the first part, 2 on the second. 0: on the floor
    uint8_t high = 0;             // of its front in the room, 0: as its picture says

    bool is_card() const { return body == kCard || body == kBall; }
    bool operator==(const Solid& other) const;
};

// Where a body stands.
struct SolidPlace {
    double x = 0, y = 0, z = 0;  // of the lower left corner of its picture
    double u = 0, v = 0;         // the upper left corner of the picture in its texture
    int rows = 0;                // of the picture down to that corner
    uint8_t flags = 0;           // more for all corners
    // The columns of its picture where another one like it touches its left and its right end: nobody sees its sides there, and the one
    // that is drawn later would show them over the other.
    int joined[2] = {-1, -1};
    int scene = -1;              // the game on its screen (arcade_scenes.h). -1: that shows its picture, like everything else
    int mirrored = 0;            // how wide its picture is, if that and the body are the other way round (shape_maker.h)
    // The way to who looks at it, if it does not stand upright. Then all its faces are in the order for that one, and nothing else is made (shape_maker.h).
    double eye[3] = {0, 0, 0};
    int walls = -1;              // the kind of those around it (wall_styles.h), for what is of their stone. -1: none
};

struct SolidFaces {
    // Where it touches the floor: the middle, and half its size with two pixels more for a soft edge (AroundFoot::kEdge).
    struct Foot {
        double x = 0, y = 0, z = 0, wide = 0, deep = 0;
        bool round = false;
    };
    std::vector<Corner> corners;  // four for each face from the back to the front: upper left, upper right, lower left and lower right
    std::vector<Foot> feet;
};
void add_solids(const Solid* parts, int count, const SolidPlace& place, SolidFaces& to);

// Where a pixel of the picture is: how far north of the picture's foot and how high. For a card that is its foot.
struct SolidSpot {
    enum Kind { kNothing, kCard, kSolid } kind = kNothing;
    double north = 0, rise = 0;
};
SolidSpot find_solid(const Solid* parts, int count, int rows, double column, double row);

// The bytes of a corner's colour.
uint32_t body_colour(double across, double down, double light, int matter);
// Whether something with this highest byte of them is polished. Then the last digit of its light is none, but says what comes next. Whoever changes that light later leaves it as
// it is (corner_light.h).
constexpr bool is_polished(uint32_t matter) { return !(matter & kIsCard) && kSurfaces[matter % 32].small > 0; }
// The small light on something polished (Surface::small) would be all over a broad flat face or nowhere on it. So only what is round or narrow has it, and this writes
// that into the last digit of the light of its four corners: the upper left, the upper right, the lower left and the lower right one. If it is not `alone`, it is one of
// the many that a surface is laid of, which may be narrow and lie on a broad one. So is what ends in the middle of a round plate. Nor has what turns within a pixel and is
// no metal, unless it is an edge that runs across the picture. What is made to catch the light has it all over, like the board on the shoulder of a chest: that is `meant` for it.
void find_small_light(Corner* face, bool alone = true, bool meant = false);
// Whether a face with this corner has no form of its own: the shade of something, light on it, or water that runs down there (IS_SOFT in shader_set.cpp)
bool is_soft(const Corner& corner);

}  // namespace beyond
