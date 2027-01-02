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
    static constexpr int kTints = 4;  // that a stone may have beside the colour of its wall (StoneVariety)
    // Of each material from the one in the light to that in the shade
    enum Colour : uint16_t {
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
        kPumpkin, kDeepPumpkin, kPalePumpkin, kPumpkinShade, kFlesh, kStalk, kCandle,  // pumpkins.h
        kCrust, kYolk,                                              // food.h. The canvas has no room for more.
        kTops,                                                      // of walls, one for every kind of dungeon (wall_stones.h)
        kWalls = kTops + WallStones::kKinds,                        // and the tones of their stones, five for each, from the dark of the joints to the light
        kOfOneStone = kWalls + WallStones::kKinds * kTones,         // and the tints that single stones of a wall have, in the tone that all of them are in
        kOfHouses = kOfOneStone + WallStones::kKinds * kTints,      // the same tones and tints for each kind of house (house_walls.h)
        kOfWood = kOfHouses + kHouseKinds * (kTones + kTints),         // the wood around the ancient ruins (wood_floor.h), its haze and what stands in that
        kWoodEarth = kOfWood, kWoodMoss, kVioletBark, kLeafLight, kGreenHaze, kGreenDusk,
        kGlobeSnow, kGlobeFoot,                                     // Beside them in that row: a globe of glass that has broken (globe_shards.h) keeps the colours of its drawing.
        kPotGold, kPotNeck, kPotBelt, kPotBelly, kPotInside,        // The fields of a clay pot (painted_shaders.h) for those shaders that do not paint them,
        kPlates,                                                    // and for each kind of wall around it the plate on which it stands, with its worn edge (of_plate)
        kColours = kPlates + 2 * (kAllWalls + 1)
    };
    // The slates of the houses and the ropes of wood around them have the colours of their tiles.
    static constexpr Colour kSteelBlue = kSlate, kDarkSteelBlue = kDarkSlate, kWineRed = kRed, kDarkWineRed = kDarkRed, kLeafGreen = kGreen, kDarkLeafGreen = kDarkGreen,
                            kRope = kTan, kDarkRope = kBrown;
    static Colour of_wall(int kind, int tone) { return static_cast<Colour>(is_house_kind(kind) ? kOfHouses + (kind - kHouseWalls) * (kTones + kTints) + tone : kWalls + kind * kTones + tone); }
    static Colour of_one_stone(int kind, int tint) { return static_cast<Colour>(is_house_kind(kind) ? of_wall(kind, kTones) + tint : kOfOneStone + kind * kTints + tint); }
    static Colour of_plate(int kind, bool edge) { return static_cast<Colour>(kPlates + 2 * (kind >= 0 && kind < kAllWalls ? kind : kAllWalls) + (edge ? 1 : 0)); }  // -1: no walls
    static constexpr int kField = 4;  // pixels of each, across and down

    static constexpr int kPerRow = kOfWood;  // the second row begins with the wood
    static constexpr int kRows = (kColours + kPerRow - 1) / kPerRow;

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
struct ShadePaint;
ShadePaint haze_of(PaintBox::Colour colour);  // for a shade that hides things with that (corner_light.h)
// The same for a window of a house or for the light around it. By its place in the field of its colour a shader knows which one that is (hour_shaders.h), and
// `sleeps` is House::sleeps. What is `only_at_night` cannot be seen by day.
Modeller::Paint of_window(Modeller::Paint paint, double sleeps, bool only_at_night = false);
// Stone in a tone of a wall, and as smooth as that is (wall_roughness). The shader knows it by the quarter of a pixel that it shows (body_shaders.h).
Modeller::Paint wall_paint(int kind, int tone, double light = 1);
// The one stone that a floor's walls are of (own_tone), for whatever is cut from the same. Its edges are bright only where light finds them, and it is lighter where it looks up
// (from_above, stone_shaders.h). The shader knows it by the quarter of a pixel in its column. What `lies` on the steps of a low wall looks up with all of its front. That is
// no edge, so it has none of that light.
Modeller::Paint own_paint(int kind, double light = 1, bool lies = false);
// As smooth and lit in the same way, but in any tone of that wall, for what has to stand out from it
Modeller::Paint toned_paint(int kind, int tone, double light = 1, bool lies = false);
// The same where it stands out into the light that falls from the windows of a hall. What looks up there is lighter still.
Modeller::Paint open_paint(int kind, double light = 1);
// The same in one of the tints that single stones have (StoneVariety), for what is laid from many. `dice` says in which, from 0 to 1.
Modeller::Paint tinted(int kind, const Modeller::Paint& own, double dice);
bool is_lit_from_above(double column);  // of its paint
// The same column where a flame burns right before it, with so much of its light, from 0 to 1 (own_stone, stone_shaders.h). It is another one at every corner of a face.
double column_by_light(double column, double much);

}  // namespace beyond
