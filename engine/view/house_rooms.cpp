#include "view/house_rooms.h"

#include <algorithm>
#include <iterator>

namespace beyond {

namespace {

using Box = PaintBox;

constexpr HouseRoom kRooms[] = {
    {8, Box::kCream, Box::kDarkRosy, {{-1, false}, {1, true}, {-1, false}, {1, false}}},
    {9, Box::kLinen, Box::kSea, {{1, false}, {-1, true}, {0, false}, {0, false}}},
    {11, Box::kCream, Box::kLeaf, {{0, true}, {1, false}, {0, false}, {0, false}}},
    {12, Box::kTan, Box::kRust, {{0, false}, {1, false}, {0, false}, {0, false}}},
    {13, Box::kPaleMauve, Box::kMauve, {{1, true}, {0, true}, {0, false}, {0, false}}},
    {14, Box::kOchre, Box::kWine, {{-1, false}, {1, false}, {0, false}, {0, false}}},
    {15, Box::kGreyLinen, Box::kDarkSlate, {{1, false}, {-1, false}, {0, false}, {0, false}}},
    {16, Box::kLinen, Box::kTeal, {{-1, false}, {1, true}, {1, false}, {-1, false}}},
    {17, Box::kGreyLinen, Box::kDarkRosy, {{-1, false}, {1, false}, {0, false}, {0, false}}},
    {18, Box::kWarmCream, Box::kSea, {{1, true}, {-1, false}, {0, false}, {0, false}},
     {{HouseRoom::kSocks, WallFrame::kWest, 44, 54}, {HouseRoom::kCloak, WallFrame::kWest, 44, 134}, {HouseRoom::kWeaving, WallFrame::kNorth, 161, 140}, {HouseRoom::kBoard, WallFrame::kEast, 212, 164}},
     {{HouseStores::kHerbs, WallFrame::kNorth, 88}, {HouseStores::kFlowers, WallFrame::kNorth, 100}, {HouseStores::kSieve, WallFrame::kNorth, 122}, {HouseStores::kOnions, WallFrame::kWest, 66},
      {HouseStores::kGarlic, WallFrame::kWest, 108}, {HouseStores::kHerbs, WallFrame::kNorth, 196}, {HouseStores::kFlowers, WallFrame::kEast, 178}},
     {{66, 74}, {104, 74}, {84, 140}, {168, 184}}, HouseRoom::kSpoon},
    {19, Box::kCream, Box::kRust, {{1, false}, {-1, true}, {1, false}, {0, false}}, {{HouseRoom::kMugs, WallFrame::kEast, 212, 234}}},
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
