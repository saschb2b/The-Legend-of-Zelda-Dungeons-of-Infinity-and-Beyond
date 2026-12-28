#include "view/house_rooms.h"

#include <algorithm>
#include <iterator>

namespace beyond {

namespace {

using Box = PaintBox;

using Home = HouseRoom;
using In = HouseStores;
constexpr WallFrame::Side kNorth = WallFrame::kNorth, kWest = WallFrame::kWest, kEast = WallFrame::kEast;

constexpr HouseRoom kRooms[] = {
    // A potter
    {8, Box::kCream, Box::kDarkRosy, {{-1, false}, {1, true}, {-1, false}, {1, false}},
     {{Home::kApron, kWest, 44, 184}, {Home::kBowls, kEast, 212, 196}},
     {{In::kGarlic, kNorth, 58}, {In::kHerbs, kNorth, 112}, {In::kLadles, kNorth, 192}, {In::kOnions, kEast, 112}, {In::kFlowers, kWest, 118}},
     {{160, 104}, {84, 112}, {160, 172}}, Home::kPots},
    // Cowpoke Billy, with his broken leg
    {9, Box::kLinen, Box::kSea, {{1, false}, {-1, true}, {0, false}, {0, false}},
     {{Home::kRope, kWest, 44, 188}, {Home::kCrutch, kEast, 212, 97}},
     {{In::kHams, kNorth, 172, true}, {In::kOnions, kNorth, 90, true}, {In::kMaize, kNorth, 174}, {In::kHerbs, kNorth, 88}, {In::kGarlic, kWest, 128}},
     {{112, 176}, {172, 184}, {172, 76}}},
    // The old man of the food mart
    {11, Box::kCream, Box::kLeaf, {{0, true}, {1, false}, {0, false}, {0, false}},
     {{Home::kSlate, kEast, 212, 122}},
     {{In::kGarlic, kNorth, 60}, {In::kHams, kNorth, 108}, {In::kOnions, kNorth, 146}, {In::kHerbs, kNorth, 198}, {In::kMaize, kWest, 112}, {In::kOnions, kEast, 172}, {In::kGarlic, kWest, 148}},
     {{128, 92}, {120, 152}, {164, 144}}},
    // Hank, the smith
    {12, Box::kTan, Box::kRust, {{0, false}, {1, false}, {0, false}, {0, false}},
     {{Home::kLeatherApron, kEast, 212, 92}, {Home::kHorseshoes, kWest, 44, 118}},
     {{In::kTongs, kNorth, 134}, {In::kTongs, kNorth, 200}, {In::kOnions, kEast, 176}},
     {{172, 80}, {144, 152}, {100, 92}}},
    // Merv, who brews
    {13, Box::kPaleMauve, Box::kMauve, {{1, true}, {0, true}, {0, false}, {0, false}},
     {{Home::kPointedHat, kEast, 212, 80}},
     {{In::kFlowers, kNorth, 64}, {In::kLavender, kNorth, 98}, {In::kHerbs, kNorth, 134}, {In::kDesertHerbs, kNorth, 160}, {In::kLavender, kWest, 132}, {In::kFlowers, kEast, 108}, {In::kHerbs, kEast, 164}},
     {{180, 72}, {136, 152}, {128, 92}}},
    // Pete, who has been at sea
    {14, Box::kOchre, Box::kWine, {{-1, false}, {1, false}, {0, false}, {0, false}},
     {{Home::kNet, kWest, 44, 122}, {Home::kTackle, kEast, 212, 68}},
     {{In::kFish, kNorth, 108}, {In::kGarlic, kNorth, 164}, {In::kFish, kEast, 132}, {In::kLadles, kEast, 172}},
     {{164, 104}, {144, 152}, {108, 92}}},
    // The librarian. Lavender keeps the moths away
    {15, Box::kGreyLinen, Box::kDarkSlate, {{1, false}, {-1, false}, {0, false}, {0, false}},
     {{Home::kMaps, kWest, 44, 116}, {Home::kFern, kNorth, 152, 52}},
     {{In::kLavender, kNorth, 102}},
     {{128, 72}, {104, 100}, {88, 180}, {152, 124}}},
    // The elder from the desert
    {16, Box::kLinen, Box::kTeal, {{-1, false}, {1, true}, {1, false}, {-1, false}},
     {{Home::kScarves, kWest, 44, 108}, {Home::kStaff, kEast, 212, 168}},
     {{In::kDesertHerbs, kNorth, 66}, {In::kGarlic, kNorth, 92}, {In::kDesertHerbs, kNorth, 158}, {In::kDesertHerbs, kEast, 108}, {In::kFlowers, kWest, 166}},
     {{64, 68}, {104, 136}, {168, 116}, {196, 72}}},
    // Doris, who is ill and waits for a friend
    {17, Box::kGreyLinen, Box::kDarkRosy, {{-1, false}, {1, false}, {0, false}, {0, false}},
     {{Home::kShawl, kEast, 212, 82}, {Home::kHoop, kEast, 212, 152}},
     {{In::kHerbs, kNorth, 58, true}, {In::kLavender, kNorth, 132, true}, {In::kFlowers, kNorth, 88}, {In::kHerbs, kNorth, 154}, {In::kLavender, kEast, 116}},
     {{64, 168}, {92, 196}, {92, 76}, {184, 60}}},
    // The philosopher, who walks up and down when he thinks
    {18, Box::kWarmCream, Box::kSea, {{1, true}, {-1, false}, {0, false}, {0, false}},
     {{Home::kSocks, kWest, 44, 54}, {Home::kCloak, kWest, 44, 134}, {Home::kWeaving, kNorth, 161, 140}, {Home::kBoard, kEast, 212, 164}},
     {{In::kHerbs, kNorth, 88}, {In::kFlowers, kNorth, 100}, {In::kSieve, kNorth, 122}, {In::kOnions, kWest, 66}, {In::kGarlic, kWest, 108}, {In::kHerbs, kNorth, 196}, {In::kFlowers, kEast, 178}},
     {{66, 74}, {104, 74}, {84, 140}, {168, 184}}, Home::kSpoon, 1},
    // The pub
    {19, Box::kCream, Box::kRust, {{1, false}, {-1, true}, {1, false}, {0, false}},
     {{Home::kMugs, kEast, 212, 234}, {Home::kTowel, kEast, 212, 264}},
     {{In::kHams, kNorth, 146, true}, {In::kLadles, kNorth, 84, true}, {In::kHams, kNorth, 186, true}, {In::kGarlic, kEast, 318}, {In::kOnions, kWest, 344}, {In::kHerbs, kEast, 384}},
     {{128, 316}, {56, 220}, {92, 404}, {176, 392}}},
    // The lady with the garden
    {20, Box::kGreyLinen, Box::kMauve, {{1, false}, {0, true}, {0, false}, {0, false}},
     {{Home::kGardenHat, kEast, 212, 86}, {Home::kWreath, kEast, 212, 176}},
     {{In::kFlowers, kNorth, 124}, {In::kLavender, kNorth, 150}, {In::kFlowers, kNorth, 174}, {In::kHerbs, kNorth, 202}, {In::kFlowers, kNorth, 66}, {In::kLavender, kEast, 128}},
     {{160, 80}, {168, 136}, {96, 156}}},
    // The farmer
    {21, Box::kTan, Box::kOlive, {{-1, true}, {1, false}, {0, false}, {0, false}},
     {{Home::kRake, kEast, 212, 118}},
     {{In::kMaize, kNorth, 74}, {In::kGarlic, kNorth, 104}, {In::kMaize, kNorth, 138}, {In::kOnions, kNorth, 200}, {In::kHerbs, kWest, 118}, {In::kMaize, kEast, 160}},
     {{176, 60}, {64, 92}, {92, 180}}, Home::kMug},
};
constexpr HouseRoom kOther;

}  // namespace

const HouseRoom& house_room(int room) {
    const HouseRoom* const found = std::find_if(std::begin(kRooms), std::end(kRooms), [&](const HouseRoom& one) { return one.room == room; });
    return found != std::end(kRooms) ? *found : kOther;
}

}  // namespace beyond
