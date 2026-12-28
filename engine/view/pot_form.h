// What one clay pot is like. All of them are the same one, or nobody would know it for a sign: a small foot, a ball that is widest at a good third of its height, a
// deep neck and a thick rolled lip. Only which tooth of its belt is in front is a pot's own.
//
// What is a pot's own comes from the place on its floor where it stood at first. So it is the same one in his hands, in the air, in pieces and when he
// comes back. The game knows nothing of it, and it has nothing to do with what is in the pot.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "view/vector.h"

namespace beyond {

// Of the pots of a floor there are so many kinds. Each has a picture of its own (pot_paint.h).
struct PotKind {
    static constexpr int kKinds = 12;

    enum Carving : uint8_t { kRings, kWave, kTwoLines };  // below the glaze, from when the clay was wet. All have the rings of the wheel
    Carving carving = kRings;
    // Angles run once around it, from 0 to 1.
    double chip = -1, chip_deep = 0;                      // out of the outer edge of its lip: where, and how deep in pixels. Below 0: there is none
    double crack = -1, bald = -1, cloud = -1;             // a hair crack from its lip down, a spot without glaze on it, and smoke of the kiln on its raw half
    double edge = 0;                                      // the slip ends so much higher than usual,
    int tongues = 8;                                      // and has run down in so many

    static constexpr double kChipHalf = 0.02;             // so far to both sides a chip goes. It never opens the ring of the lip

    static PotKind of(int floor, int kind);
};

// The line that one sees of it from its side. It runs from the edge of its foot up its outside, over its lip and down into it, and places on it count in
// pixels of that way.
struct PotLine {
    static constexpr double kFoot = 0, kWidest = 4.50, kNeck = 9.95, kTop = 13.60, kAll = 28.59;
    static constexpr double kWall = 0.8;  // how thick it is
    // Where its painted fields end: the teeth of its belt and what is between them, the belt, and the dark of its neck and the gold of its lip. In its mouth it is brown and
    // then black.
    static constexpr double kTeeth = 4.95, kGaps = 6.78, kBelt = 8.63, kLip = 10.35, kMouth = 14.50, kBlack = 17.0;
    static constexpr double kGleam = 7.55;  // and the middle of its white gleam
    static constexpr double kWaist = 0.76, kGold = 13.20, kEdge = 6.90;  // TODO goes with pot_paint
    struct Spot {
        double wide = 0, high = 0;        // from its axis and over the floor
        double out = 1, up = 0;           // the way that it faces there
        double light = 1;                 // from above
    };
    static Spot at(double way);
    static double inside_of(double way);  // the place on its inner side right behind one on its outside
};

struct PotForm {
    static constexpr int kSides = 24;     // of the finest shape. The coarse one has half of them

    PotKind kind;
    int floor = 1, number = 0;            // the picture that it shows
    int name = 0;                         // of the pots of its floor no other has this one
    int turned = 0;                       // the picture begins at this side. The first one looks to the south, and the next ones follow to the east
    double wide = 1, high = 1;            // than the middle of all of them
    double belly = 0;                     // Its widest place is so much higher.
    double rises_x = 0, rises_y = 0;      // Its lip is not quite level.
    double oval = 0, oval_at = 0;         // and it is not quite round

    // The pot that stood at this place of a floor at first
    static PotForm of(int floor, double x, double y);
    static int name_of(double x, double y);

    // A place of its wall and the way that it faces there, from the middle of its foot. `angle` runs once around the picture from 0 to 1.
    struct Spot {
        Vector at, faces;
        double light = 1;
    };
    Spot at(double angle, double way) const;
};

}  // namespace beyond
