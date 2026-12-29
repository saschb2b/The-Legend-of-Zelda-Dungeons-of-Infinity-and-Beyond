// What one clay pot is like. All of them are the same one, or nobody would know it for a sign: a small foot, a ball that is widest at a good third of its height, a
// deep neck and a thick rolled lip. Only which tooth of its belt is in front is a pot's own.
//
// What is a pot's own comes from the place on its floor where it stood at first. So it is the same one in his hands, in the air, in pieces and when he
// comes back. The game knows nothing of it, and it has nothing to do with what is in the pot.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <array>
#include <cstdint>

#include "view/vector.h"

namespace beyond {

// The line that one sees of it from its side. It runs from the edge of its foot up its outside, over its lip and down into it, and places on it count in
// pixels of that way.
struct PotLine {
    static constexpr double kFoot = 0, kWidest = 4.72, kNeck = 10.38, kTop = 14.25, kAll = 29.85;
    static constexpr double kWall = 0.8;  // how thick it is
    // Where its painted fields end: the teeth of its belt and what is between them, the belt, and the dark of its neck and the gold of its lip. In its mouth it is brown and
    // then black.
    static constexpr double kTeeth = 5.15, kGaps = 7.10, kBelt = 9.00, kLip = 11.40, kMouth = 15.80, kBlack = 17.70;
    static constexpr double kGleam = 7.90;  // and the middle of its white gleam
    // Its ball is an egg, and its lip a ring: how far from its axis and how high their middle is, and how far they reach from there.
    struct Round {
        double wide, high, across, up;
    };
    struct Knot {
        double way, wide, high, light;
    };
    struct Profile {
        std::array<Knot, 29> knots{};
        Round ball{}, ring{};
        double middle = 0;
    };
    static const Profile& profile();
    struct Spot {
        double wide = 0, high = 0;        // from its axis and over the floor
        double out = 1, up = 0;           // the way that it faces there
        double light = 1;                 // from above
    };
    static Spot at(double way);
    static Spot at(const Profile& profile, double way);
    static double inside_of(double way);  // the place on its inner side right behind one on its outside
};

struct PotForm {
    static constexpr int kSides = 24;     // of the finest shape. The coarse one has half of them

    int floor = 1, name = 0;              // Of the pots of its floor no other has this name.
    int turned = 0;                       // Its first tooth begins at this side. The first of those looks to the south, and the next ones follow to the east.

    // The pot that stood at this place of a floor at first
    static PotForm of(int floor, double x, double y);
    static int name_of(double x, double y);

    // A place of its wall and the way that it faces there, from the middle of its foot. `angle` runs once around it from 0 to 1, from that side on.
    struct Spot {
        Vector at, faces;
        double light = 1;
    };
    Spot at(double angle, double way) const;
};

}  // namespace beyond
