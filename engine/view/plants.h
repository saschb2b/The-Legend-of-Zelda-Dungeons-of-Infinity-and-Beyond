// What grows, made of single leaves and roots, so that the wind can move each of them (plant_shaders.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/season.h"

namespace beyond {

// What the pixels cut out of a quad.
enum class PlantShape : uint8_t {
    kLeaf,    // pointed at both ends: its corners are its base, its right side, its tip and its left side
    kBark,    // of a trunk or a root, along it
    kHollow,  // the dark inside of a crown
    kPicture, // a part of the picture of a whole plant, which says all by itself
    kBlossom, // five broad petals around a yellow heart, from -1 to 1 in both directions
    kDaisy,   // the same with eight narrow ones
    kRib,     // of a cactus, across it and along it, with spines on its crest
    kStave,   // of a tub, across it and along it
};

// Every kind of plant has leaves of its own.
enum class LeafForm : uint8_t {
    kPointed,  // of forest trees and bushes
    kSprig,    // small round ones in pairs along a twig: of a clipped hedge
    kLobed,    // with three points, like ivy
    // And two of blossoms, which winter (snow.h) puts in their place
    kClump,    // of snow
    kBerries,  // three beside each other
    kSolid,    // on a rib: a whole face, without the wool and short spines of the skin
    kSpine,    // the long thorn in the middle of that wool
    // Of the forest's other trees (forest_crowns.h). A leaf is never one of those, so their numbers are free for it.
    kStrand = kClump,     // narrow ones on both sides of a twig, that fill a whole quad
    kNeedles = kBerries,  // and needles
    kRound = kSolid,      // with round lobes on both sides, of an oak
};

// The bark of a tree (kWood): with furrows, smooth and pale, in reddish scales, dead wood that has lost its own, with deep dark clefts, and with long ridges that cross each other
enum class BarkSort : uint8_t { kFurrowed, kSmooth, kScaly, kBare, kDeep, kRidged };
constexpr int kBarkSorts = 6;

// Colours of the game's own drawings: in the shade, in the light, at the tips, and of the undersides that the wind turns up. Blossoms have
// that of their hearts at last, and staves only the first two.
enum PlantColours : uint8_t { kTreeColours, kBarkColours, kBushColours, kPinkColours, kRedColours, kYellowColours, kVioletColours, kCactusColours, kTubColours, kWhiteColours,
                              kHedgeColours, kNeedleColours, kVineColours, kSilverColours, kDryColours, kPlantColours };
constexpr int kColoursOfPlant = 4;
// Nothing with these colours grows in the forest. So there they are those of its other trees (flora.h).
constexpr PlantColours kOakColours = kPinkColours, kLimeColours = kRedColours, kWillowColours = kTubColours, kFirColours = kCactusColours, kAncientColours = kNeedleColours;
extern const float kPlantPalette[kPlantColours * kColoursOfPlant][3];
extern const float kPlantWidths[kPlantColours];  // half of that of a leaf, in pixels of the game

// One corner before it is packed into the few numbers that the graphics processor gets.
struct PlantCorner {
    // Its place, but without the height that its plant has in the flat picture. Like a card it leans back towards the eye by that.
    double x = 0, y = 0, z = 0;
    int high = 0;
    double turned_x = 0, turned_y = 0;     // the way in which the surface faces there
    double light = 1;                      // from above
    PlantShape shape = PlantShape::kLeaf;
    LeafForm form = LeafForm::kPointed;
    PlantColours colours = kTreeColours;   // of a picture its number
    double across = 0, along = 0;          // where in the shape: from -1 to 1 in thirds, and from 0 to 1
    double own = 0;                        // a number from 0 to 1 that all corners of a leaf share: the higher, the lighter
    double flex = 0;                       // how far the wind bends its bough there, from 0 to 1
    int bough = 0;                         // a number below kBoughs, for its own time in the wind
    double beside = 0;                     // of the middle of that bough, from -1 to 1
    double sway = 0;                       // how much of the lean of the whole plant it takes part in, from 0 to 1

    static constexpr int kBoughs = 64;
    Corner packed() const;
};
int bough_of(const Corner& corner);
int high_of(const Corner& corner);        // over its place

// What a quad is of a plant, for whoever wants to know how high that stands (height_map.h).
enum class PlantPart : uint8_t {
    kNothing,  // of the leaves around something solid, which reach beyond it, or below a crown
    kCrown,
    kWhole,    // a low plant in one picture, which leans back from its foot
    kStem,
};
PlantPart part_of(const Corner& corner);
// Where on the picture of a crown it is, or on its dark inside, from -1 to 1 in both directions. They are round, and nothing is outside of them. False if it is
// of something else.
bool find_on_crown(const Corner& corner, float (&on)[2]);

// Whatever grows in one place. The lighter qualities show pictures of all of them (plant_page.h).
enum PlantPicture : uint8_t {
    kForestCrown, kForestTrunk, kBushPicture, kFlowersPicture, kYellowPicture, kCactusPicture, kGreenCrown, kPinkCrown, kTubPicture, kPinkBush,
    kHedgePicture,  // hedges.h
    // The other trees of the forest (forest_trees.h), only on its page
    kOakCrown, kLimeCrown, kFirCrown, kWillowCrown, kAncientCrown, kSmoothTrunk, kScalyTrunk, kBareTrunk,
    kPlantPictures
};
// Some of these pictures: one bit for each, and one for all that a meadow is made of.
using PlantSet = uint32_t;
constexpr PlantSet only(PlantPicture picture) { return 1u << picture; }
constexpr PlantSet kNoPlants = 0, kMeadowPlants = 1u << kPlantPictures, kAllPlants = 2 * kMeadowPlants - 1;

struct Tree {
    enum Kind : uint8_t { kCrown, kClipped, kLobed, kCactus, kFlowers, kOak, kLime, kWillow, kFir, kAncient };
    // The boughs of its crown (crowns.h): around its widest place, above them, and on its top
    static constexpr int kRings = 3;
    uint8_t left = 0, top = 0;     // the piece of the sheet that it stands for (pieces.h)
    double middle = 0, high = 0;   // of the crown in its picture: from the left, and over its foot
    double leaf = 6;               // how long most leaves are
    double soft = 1;               // how far the wind bends its boughs
    PlantColours colours = kTreeColours;
    double radius = 0, rise = 0;   // of the crown at its widest, and how much higher its top is than that place
    double bulge = 0;              // the radius of a bough
    int boughs[kRings] = {};
    double trunk = 0;              // its radius. 0: none is seen
    double stands = 0;             // so far north of the foot the middle of the trunk is, or that of what has no crown
    int roots = 0;
    PlantPicture picture = kBushPicture, foot = kTubPicture;  // the second one is that of its trunk or tub
    double tub = 0;                // the radius of the one that it stands in. 0: none
    bool blooms = false;           // Its crown is made of blossoms instead of leaves.
    PlantColours blossoms = kPinkColours;
    double behind = 0;             // so far north of it stands another one, a little smaller. 0: none
    Kind kind = kCrown;
    LeafForm form = LeafForm::kPointed;
    bool snows = false;            // It is winter: snow lies on it, and berries take the place of its blossoms.
    Season season = {};            // of all other times of the year (season_leaves.h)
    BarkSort bark = BarkSort::kFurrowed;
    bool has_crown() const { return kind != kCactus && kind != kFlowers; }
    bool has_foot() const { return trunk > 0 || tub > 0; }
    PlantSet pictures() const { return only(picture) | (has_foot() ? only(foot) : kNoPlants); }
    int above(PlantPicture shown) const;  // so much of this picture of it (kPlantCells) lies above the middle of its crown, or above its foot
};
const Tree* find_tree(int left, int top);
std::vector<Tree> all_trees(int floor);  // and whatever else grows there. What Link can cut and carry is in flora.h
const Tree& large_tree();
int variants_of(const Tree& tree);  // so many of its crowns differ from each other

// The corners of one, four for each quad, where the lower left corner of its picture is at 0. Every variant is another one of its kind.
struct Plant {
    std::vector<Corner> foot;   // trunk and roots, which others may hide
    std::vector<Corner> crown;
};
constexpr int kTreeVariants = 6;
// From where a plant is seen: what a step north and one up are in the picture of the camera. These are the game's.
struct PlantSight {
    double cosine = 0.829, sine = 0.559;
    bool around = false;                        // It goes around the plant, which needs all of its sides then, and a trunk as tall as it looks.
    bool coarse = false;                        // In the lighter qualities that has fewer quads.
    bool is_low() const { return sine > 0.7; }  // Below the crown one sees where the trunk goes on.
};
Plant grow_tree(const Tree& tree, int variant, const PlantSight& sight = {}, int wood = -1);  // `wood`: the trunk it stands on, if that has another number
// With half as many leaves, which are larger. The lighter qualities show those to an eye that goes around the player.
inline Tree with_large_leaves(Tree tree) {
    tree.leaf *= 1.4;
    return tree;
}
// Leaves that are so much lighter or, below 0, darker, from -1 to 1. Not for a net, whose picture says how light it is.
void tint_leaves(std::vector<Corner>& plant, double tone);
// Everything stands so much further east with every pixel of its height.
void lean_plant(std::vector<Corner>& plant, double to_east);
// Turns it around the middle of its tree, so many degrees from the south to the west. Leaves only grow where the camera of the game sees them.
void turn_plant(std::vector<Corner>& plant, double middle, double to_west);

// Where the pictures of all of them lie on their canvas (plant_page.h), in pixels of the game. All variants of a kind are side by side.
struct PlantCell {
    int left = 0, top = 0, width = 0, height = 0;
    int above = 0;  // Tree::above
    int variants = kTreeVariants;
};
constexpr PlantCell kPlantCells[kPlantPictures] = {
    {0, 0, 72, 68, 35}, {0, 68, 56, 40, 37}, {0, 108, 24, 27, 13}, {144, 108, 22, 27, 21, 4}, {232, 108, 26, 27, 15, 4}, {136, 196, 24, 27, 25, 12},
    {0, 135, 36, 41, 20}, {216, 135, 36, 41, 20}, {336, 68, 32, 32, 29, 3}, {0, 176, 34, 46, 28, 4},
    {136, 177, 18, 18, 9, 16},
    // Below the meadow
    {0, 241, 72, 62, 29, 2}, {144, 241, 66, 70, 31, 2}, {276, 241, 64, 82, 28, 2}, {0, 317, 72, 74, 30, 1}, {72, 317, 72, 80, 41, 1},
    {152, 340, 56, 40, 37, 2}, {264, 340, 56, 40, 37, 2}, {376, 340, 56, 40, 37, 1},
};
// Seen from the side a crown is higher over its middle than below it.
inline int above_middle(const Tree& tree, PlantPicture picture, const PlantSight& sight) { return tree.above(picture) + (picture == kForestCrown && sight.is_low() ? 4 : 0); }
constexpr int kPlantCanvasWidth = kTreeVariants * 72, kPlantCanvasBottom = 223;  // of these. The meadow follows below them, and in the forest its other trees
constexpr int kForestCanvasTop = 241, kForestCanvasBottom = 397;
// The same plant as a net of a few quads that show its picture, `size` times as large as that. `own` says which variant it is.
Plant grow_net(const Tree& tree, int variant, const PlantSight& sight = {}, double size = 1);

// Puts such a plant somewhere else, turned around if `mirrored`. `number` makes its boughs move at other times than those of others.
void plant_there(const std::vector<Corner>& plant, double x, double y, double z, bool mirrored, int number, std::vector<Corner>& to);

}  // namespace beyond
