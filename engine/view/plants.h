// What grows, made of single leaves and roots, so that the wind can move each of them (plant_shaders.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

// What the pixels cut out of a quad.
enum class PlantShape : uint8_t {
    kLeaf,    // pointed at both ends: its corners are its base, its right side, its tip and its left side
    kBark,    // of a trunk or a root, along it
    kHollow,  // the dark inside of a crown
    kPicture, // a part of the picture of a whole plant, which says all by itself
};

// Colours of the game's own drawings: in the shade, in the light, at the tips, and of the undersides that the wind turns up.
enum PlantColours : uint8_t { kTreeColours, kBarkColours, kBushColours, kPlantColours };
constexpr int kColoursOfPlant = 4;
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
    PlantColours colours = kTreeColours;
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

// A tree or a bush.
struct Tree {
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
    double stands = 0;             // so far north of the foot the middle of the trunk is
    int roots = 0;
};
const Tree* find_tree(int left, int top);
const Tree& large_tree();
const Tree& bush();  // that Link can cut and carry

// The corners of one, four for each quad, where the lower left corner of its picture is at 0. Every variant is another one of its kind.
struct Plant {
    std::vector<Corner> foot;   // trunk and roots, which others may hide
    std::vector<Corner> crown;
};
constexpr int kTreeVariants = 6;
// From where a plant is seen: what a step north and one up are in the picture of the camera. These are the game's.
struct PlantSight {
    double cosine = 0.829, sine = 0.559;
    bool is_low() const { return sine > 0.7; }  // Below the crown one sees where the trunk goes on.
};
Plant grow_tree(const Tree& tree, int variant, const PlantSight& sight = {});

// Where the pictures of all of them lie on their canvas (plant_page.h), in pixels of the game: the crowns of trees, what these stand on, and
// bushes. All variants of a kind are side by side.
struct PlantCell {
    int top = 0, width = 0, height = 0;
    int above = 0;  // so much of it lies above the middle of the crown, or above the foot
};
constexpr PlantCell kPlantCells[kPlantColours] = {{0, 72, 68, 35}, {68, 56, 40, 37}, {108, 24, 25, 12}};
constexpr int kPlantCanvasWidth = kTreeVariants * 72, kPlantCanvasBottom = 133;  // of these. More follows below them
// The same plant as a net of a few quads that show its picture, `size` times as large as that. `own` says which variant it is.
Plant grow_net(const Tree& tree, int variant, const PlantSight& sight = {}, double size = 1);

// Puts such a plant somewhere else, turned around if `mirrored`. `number` makes its boughs move at other times than those of others.
void plant_there(const std::vector<Corner>& plant, double x, double y, double z, bool mirrored, int number, std::vector<Corner>& to);

}  // namespace beyond
