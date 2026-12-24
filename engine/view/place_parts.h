// Where the pictures of the title's place have what, in pixels of the game (made by tools/place_pictures.py).
#pragma once

#include "draw/graphics.h"

namespace beyond::place_parts {

constexpr int kPlaceWidth = 704, kPlaceHeight = 304, kPlaceFine = 3;  // so many pixels are one of the game
constexpr Area kPath{0, 0, 224, 304};
constexpr Area kGrass{228, 0, 114, 114};
constexpr Area kBed{228, 124, 120, 60};
constexpr Area kMoat{228, 192, 120, 60};
constexpr Area kGreat{458, 0, 76, 134};
constexpr Area kGateTower{538, 0, 56, 70};
constexpr Area kSmall{598, 0, 62, 92};
constexpr Area kWall{360, 243, 192, 58};
constexpr Area kRing{352, 66, 96, 14};
constexpr Area kMerlon{352, 82, 48, 12};
constexpr Area kTop{552, 192, 32, 16};
constexpr Area kGate{538, 84, 36, 62};
constexpr Area kRound{458, 142, 56, 56};
constexpr Area kSlates{604, 212, 56, 56};
constexpr Area kLead{406, 126, 8, 8};
constexpr Area kCurb{352, 222, 192, 16};
constexpr Area kPlanks{352, 102, 24, 48};
constexpr Area kChain{398, 142, 3, 72};
constexpr Area kBeam{380, 102, 20, 8};
constexpr Area kHolder{396, 126, 9, 15};

constexpr int kSkyWidth = 512, kSkyHeight = 512, kSkyFine = 3;  // so many pixels are one of the game
constexpr Area kCloudsFar{0, 0, 512, 64};
constexpr Area kCloudsNear{0, 64, 512, 128};
constexpr Area kCover{0, 192, 512, 128};
constexpr Area kMountains{0, 320, 512, 80};
constexpr Area kWoods{0, 400, 512, 64};
constexpr Area kMoon{0, 464, 48, 48};

constexpr int kWest = 240, kNorth = 116;  // the corner of the path's picture in the place
constexpr int kSlatesAgain = 40;          // after so many pixels the slates begin anew
constexpr int kCurbCell = 24;              // from one stone of the bank to the next

}  // namespace beyond::place_parts
