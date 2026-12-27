// The stones of the castle's outer wall. The game shows it as one plain colour with a line at its foot. Here it gets courses of cut stone,
// a plinth, a coping and battlements in the same colours, and what years of rain have made of them: dark streaks, wet joints and moss.
//
// Plain data in and out, so it can be tested by itself. rampart.h says what is built with it.
#pragma once

#include <vector>

#include "core/png.h"
#include "draw/graphics.h"

namespace beyond {

struct RampartStones {
    // Rows of every wall from the back of its coping to the ground: the coping from above and from the front, courses of stones, the slope
    // of the plinth, and the plinth.
    static constexpr int kDeep = 6, kCoping = 4, kCourse = 6, kSlope = 2, kPlinth = 9;
    static constexpr int kWall = 3, kTall = 6;  // courses of the wall and of the tower
    static constexpr int kOthers = kDeep + kCoping + kSlope + kPlinth, kWallRows = kOthers + kWall * kCourse, kTowerRows = kOthers + kTall * kCourse;

    // Where the picture has what. All of it is surrounded by pixels that go on with it.
    static constexpr int kMargin = 4, kLower = kWallRows + 3 * kMargin;
    static constexpr Area kFront{kMargin, kMargin, 320, kWallRows};
    static constexpr Area kSide{kMargin, kLower, 64, kWallRows};
    static constexpr Area kTower{76, kLower, 56, kTowerRows};  // half of the way around it
    static constexpr Area kWalk{140, kLower, 32, 32};           // begins again at its edges
    static constexpr Area kFloor{180, kLower, 36, 36};          // of the tower
    static constexpr Area kButtress{224, kLower, 12, 26};
    static constexpr int kButtressCap = 4;                      // rows of its sloping top
    static constexpr Area kMerlon{244, kLower, 12, 9}, kMerlonTop{244, kLower + 17, 12, kDeep};
    static constexpr int kMerlons = 4, kNextMerlon = 20;        // kinds side by side, and so far from one to the next
    // The cracked place of the front after somebody has blown it open: so many columns from this one on, without the coping
    static constexpr int kBreachFrom = 176;
    // The hole that a bomb leaves is at least so wide to both sides of its middle, and so high below the stone that hangs from its lintel.
    static constexpr int kHoleHalf = 9, kHoleHigh = 19;
    static constexpr Area kBreach{244, kMerlonTop.y + kDeep + 2 * kMargin, 48, kWallRows - kDeep - kCoping};
    static constexpr int kWidth = kFront.width + 2 * kMargin, kHeight = 120;  // whole tiles (room_picture.h)

    // A thread of water that runs from the coping to the ground, down the joints between the stones. Every place counts from the corner of
    // the front.
    struct Place {
        int across, row;
    };
    using Thread = std::vector<Place>;
    static std::vector<Thread> threads();
};

Pixels paint_rampart();

}  // namespace beyond
