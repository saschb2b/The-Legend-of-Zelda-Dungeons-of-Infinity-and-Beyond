// The colours of what is built for the village out of shapes (village_models.h, houses.h, furniture.h): those of the game's own tiles. They lie on the
// canvas with the flat pictures, side by side. So a wall has its colour also where the tile that shows it is not in the picture any more.
#pragma once

#include <cstdint>

#include "core/png.h"
#include "draw/graphics.h"
#include "view/modeller.h"
#include "view/wall_stones.h"
#include "view/wall_styles.h"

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
        kRuby, kGarnet, kAmethyst, kPaleAmethyst, kTopaz, kJade, kEmerald, kQuartz, kSapphire, kOre, kPaleOre, kRustyOre, kCitron,  // what grows in the mines
        kGreyWood, kDarkGreyWood, kStrawInside,                     // crates that have stood outside
        kDullGlow, kGlow, kHotGlow, kHottestGlow, kAsh,             // what glows. The light of Matter::kFire makes these brighter
        kCoal, kSootyStone, kMossyStone,                            // and what lies in the strong light of a fire, which makes green olive
        kNeonPink, kNeonTeal,                                       // glass tubes with light in them
        kWarmCream, kDimGlow,                                       // the light parts of the fronts of houses, and what glows softly behind a window
        kReed, kDarkReed, kPaleReed, kMossStone, kPaleMossStone,    // the hut in the south
        kCarmine, kCoral, kBlush,                                   // the masks beside the last way, lighter than drawn: little light gets there
        kPaleMintStone, kMintStone, kOldCopper, kWornCopper,        // the gate and the weathercock of the square, and the iron of its shop. The sun
        kSlateViolet, kPaleSlateViolet,                             // is golden there, so these are a little bluer than drawn
        kSnow, kIce,                                                // snow.h
        kTops,                                                      // of walls, one for every kind of dungeon (wall_stones.h)
        kWalls = kTops + WallStones::kKinds,                        // and the tones of their stones, five for each, from the dark of the joints to the light
        kColours = kWalls + WallStones::kKinds * kTones
    };
    // The slates of the houses and the ropes of wood around them have the colours of their tiles.
    static constexpr Colour kSteelBlue = kSlate, kDarkSteelBlue = kDarkSlate, kWineRed = kRed, kDarkWineRed = kDarkRed, kLeafGreen = kGreen, kDarkLeafGreen = kDarkGreen,
                            kRope = kTan, kDarkRope = kBrown;
    static Colour of_wall(int kind, int tone) { return static_cast<Colour>(kWalls + kind * kTones + tone); }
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

Modeller::Paint painted(PaintBox::Colour colour, Matter::Kind matter, double light = 1, double foot = 0.75, uint8_t flags = 0);
// Stone in a tone of a wall, and as smooth as that is (wall_roughness). The shader knows it by the quarter of a pixel that it shows (body_shaders.h).
Modeller::Paint wall_paint(int kind, int tone, double light = 1);

}  // namespace beyond
