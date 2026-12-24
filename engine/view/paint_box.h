// The colours of what is built for the village out of shapes (village_models.h, houses.h, furniture.h): those of the game's own tiles. They lie on the
// canvas with the flat pictures, side by side. So a wall has its colour also where the tile that shows it is not in the picture any more.
#pragma once

#include <cstdint>

#include "core/png.h"
#include "draw/graphics.h"
#include "view/modeller.h"
#include "view/wall_stones.h"

namespace beyond {

class PaintBox {
public:
    // Of each material from the one in the light to that in the shade
    enum Colour : uint8_t {
        kPaleStone, kLightStone, kStone, kDarkStone, kHollow,       // what is cut from stone in the village, and the dark inside of everything
        kCream, kTan, kBrown, kDark, kBark, kStraw, kOlive,         // plaster and wood
        kSlate, kDarkSlate, kRed, kDarkRed, kGreen, kDarkGreen,     // roofs
        kGold, kDullGold, kDarkGold, kPaleIron, kIron, kDarkIron,   // the house of the jeweller
        kDeepWater, kTeal, kMint, kCopper, kRose, kPink, kRust, kSoot,
        kPine, kHoney, kUmber, kOchre,                              // furniture
        kLinen, kGreyLinen, kSky, kSea, kRosy, kDarkRosy,           // beds
        kMauve, kPaleMauve, kBlueGlass, kPaleGlass, kNight,         // jars and panes
        kWine, kPaper, kSpice, kScarlet, kAmber, kLeaf, kForest,    // books, and what stands beside them
        kSteel, kPaleSteel, kDullSteel, kBlack, kSandStone, kCreamStone, kOldStone, kEmber, kFlame, kMeat,
        kRuby, kGarnet, kAmethyst, kPaleAmethyst, kTopaz, kJade, kEmerald, kQuartz, kSapphire, kOre, kPaleOre,  // what grows in the mines
        kGreyWood, kDarkGreyWood, kStrawInside,                     // crates that have stood outside
        kGlow, kHotGlow, kHottestGlow, kAsh,                        // what glows. The light of Matter::kFire makes these brighter
        kCoal, kSootyStone,                                         // and what lies in the strong light of a fire
        kNeonPink, kNeonTeal,                                       // glass tubes with light in them
        kTops,                                                      // of walls, one for every kind of dungeon (wall_stones.h)
        kColours = kTops + WallStones::kKinds
    };
    static constexpr int kField = 4;  // pixels of each, across and down

    explicit PaintBox(Graphics& graphics) : graphics_(graphics) {}
    void open();
    void close();
    void lay() const;  // on the present target, which is that canvas
    static Pixels picture();

private:
    Graphics& graphics_;
    int texture_ = 0;
};

// For a model whose own picture begins at 0 (ModelSpace::u).
Modeller::Paint painted(PaintBox::Colour colour, Matter::Kind matter, double light = 1, double foot = 0.75, uint8_t flags = 0);

}  // namespace beyond
