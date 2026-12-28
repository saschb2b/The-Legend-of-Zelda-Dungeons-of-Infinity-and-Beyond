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
    {8, Box::kCream, Box::kDarkRosy, {{-1, false}, {1, true}, {-1, false}, {1, false}}},
    {9, Box::kLinen, Box::kSea, {{1, false}, {-1, true}, {0, false}, {0, false}}},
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
    {15, Box::kGreyLinen, Box::kDarkSlate, {{1, false}, {-1, false}, {0, false}, {0, false}}},
    {16, Box::kLinen, Box::kTeal, {{-1, false}, {1, true}, {1, false}, {-1, false}}},
    {17, Box::kGreyLinen, Box::kDarkRosy, {{-1, false}, {1, false}, {0, false}, {0, false}}},
    // The philosopher, who walks up and down when he thinks
    {18, Box::kWarmCream, Box::kSea, {{1, true}, {-1, false}, {0, false}, {0, false}},
     {{Home::kSocks, kWest, 44, 54}, {Home::kCloak, kWest, 44, 134}, {Home::kWeaving, kNorth, 161, 140}, {Home::kBoard, kEast, 212, 164}},
     {{In::kHerbs, kNorth, 88}, {In::kFlowers, kNorth, 100}, {In::kSieve, kNorth, 122}, {In::kOnions, kWest, 66}, {In::kGarlic, kWest, 108}, {In::kHerbs, kNorth, 196}, {In::kFlowers, kEast, 178}},
     {{66, 74}, {104, 74}, {84, 140}, {168, 184}}, Home::kSpoon, 1},
    {19, Box::kCream, Box::kRust, {{1, false}, {-1, true}, {1, false}, {0, false}},
     {{Home::kMugs, kEast, 212, 234}}},
    {20, Box::kGreyLinen, Box::kMauve, {{1, false}, {0, true}, {0, false}, {0, false}}},
    {21, Box::kTan, Box::kOlive, {{-1, true}, {1, false}, {0, false}, {0, false}}},
};
constexpr HouseRoom kOther;

}  // namespace

const HouseRoom& house_room(int room) {
    const HouseRoom* const found = std::find_if(std::begin(kRooms), std::end(kRooms), [&](const HouseRoom& one) { return one.room == room; });
    return found != std::end(kRooms) ? *found : kOther;
}

}  // namespace beyond
