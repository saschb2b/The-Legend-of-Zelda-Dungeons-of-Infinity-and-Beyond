// What rises over the walls of the arcade in the village: an old workshop that somebody has filled with machines. Brick between posts of steel, and a gallery all around it over
// the heads. Its lamps throw their light up the wall, a duct brings the air, and high in the north a cucco runs through its tubes.
#pragma once

#include "view/hall.h"

namespace beyond {

const Hall& hall_of_the_arcade();

// Of that gallery, over the crown of the walls below: its floor, its rail, and how far it stands out. Seen from above it is narrow at the sides, or it would lie over the signs.
struct ArcadeGallery {
    static constexpr double kEdge = 40;  // So far from the corner of the hall its floor begins.
    static constexpr double kFloor = 29.2, kRail = 44.6;
    static constexpr double kMirror = 5.4, kBox = 48.8;  // and the mirrors of the lamps on that rail (arcade_spots.h): so far before its edge, and how high
    static double wide(const UpperStorey::Run& run, bool is_around) { return is_around ? 17 : run.is_across() ? 16 : 10; }
    // The ducts at both sides, and where they blow into the hall: so far along the wall, a pipe that leads out from there and down (`kBlows`), and so long
    static constexpr double kDuct = 67, kDuctOut = 13, kMouths[] = {132.6, 256}, kMouth = 13.5;
    static constexpr Vector kBlows{0, 0.80, -0.60};  // along the wall, out from it and up
};

}  // namespace beyond
