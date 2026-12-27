// How the trees of the forest differ in their wood (wood.h): each has roots of its own, that wood_maker.cpp grows.
//
// Turns are degrees from the south to the east, and all else is pixels of the game. The game holds whoever walks against such a tree 24 of them beside its
// middle and 17 south of it. That is how far their roots reach.
#pragma once

#include "view/plants.h"

namespace beyond {

// One that comes out of the trunk as a rib, turns away from it and lies on the ground
struct Root {
    double turn;        // where it goes
    double far;         // from the middle of the trunk to its end
    double thick;       // from its middle to its skin, where it leaves the trunk
    double ends = 0.75; // what is left of that at its end
    double winds = 1;   // so far to both sides
    double twists = 0;  // so many degrees further its rib is high up on the trunk
    double lifts = 0;   // so much higher than others it stands beside the trunk
};

// A smaller one, that begins inside of the trunk or of another one
struct Branch {
    double turn, from;   // where it begins
    double to_turn, far; // and where it ends
    double thick;
    double high = 0;     // over the ground in its middle, if it leaves that
    double climbs = 0;   // so high up the trunk it goes on as a rib
};

// What else is on one of them. Where the last number of a line is 0 there is nothing.
struct Guests {
    struct Burl {                       // a round lump on its trunk
        double turn = 0, up = 0, thick = 0;
    } burl;
    struct Vine {                       // of ivy, from the ground up to there
        double turn = 0, to_turn = 0, high = 0;
    } ivy[2];
    struct Shelf {                      // of fungus
        double turn = 0, up = 0, wide = 0;
    } shelf[3];
    struct Fallen {                     // a leaf that lies on it or beside it
        double turn = 0, far = 0;
    } leaf[2];
};

struct TreePlan {
    double leans = 0;    // to the east, with every pixel of height
    double thick = 7.4;  // the trunk between its ribs
    double foot = 2.4;   // and so much more on the ground
    double ends = -1;    // the height at which it ends, where only the roots carry it
    int roots = 0;
    Root root[8] = {};
    int branches = 0;
    Branch branch[12] = {};
    Guests guests = {};
};

constexpr TreePlan kTreePlans[kTreeVariants] = {
    // As the game draws it: one root comes towards us, one goes to each side of that, and further back two more look out.
    {0.02, 7.4, 2.4, -1,
     5, {{-3, 17.2, 4.1, 0.86, 0.7, 8}, {62, 21.4, 3.9, 0.74, 1.5, -12}, {-66, 22.0, 4.1, 0.78, 1.5, 14}, {106, 25.0, 3.3, 0.74, 1.6, -8}, {-110, 25.2, 3.4, 0.80, 1.8, 10}},
     8, {{57, 12, 34, 20.0, 2.1}, {-62, 13, -38, 20.2, 2.3}, {104, 13, 84, 23.4, 1.8}, {-106, 14, -89, 23.6, 1.9}, {24, 8, 18, 16.8, 1.6, 0, 13}, {-30, 8, -23, 17.0, 1.9, 0, 15}, {-84, 9, -80, 15.8, 1.4, 0, 11}, {84, 8, 78, 16.4, 1.5, 0, 12}},
     {{}, {}, {}, {{38, 12.6}}}},
    // A broad foot
    {-0.03, 8.0, 3.6, -1,
     7, {{9, 17.3, 4.0, 0.80, 0.8, -8}, {-25, 18.0, 3.5, 0.78, 0.9, 8}, {48, 20.8, 4.0, 0.72, 1.4, 0}, {-67, 22.4, 4.3, 0.76, 1.3, -8}, {85, 24.4, 3.4, 0.70, 1.7, 10}, {117, 25.0, 3.4, 0.76, 1.2, 0}, {-106, 25.4, 3.6, 0.78, 1.9, 0}},
     8, {{52, 12, 68, 22.4, 2.2}, {-62, 13, -46, 20.8, 2.4}, {8, 10, 27, 17.8, 1.7}, {-100, 14, -87, 23.8, 1.9}, {29, 9, 31, 16.4, 1.4, 0, 12}, {-9, 9, -8, 16.4, 1.3, 0, 14}, {-45, 9, -42, 16.6, 1.5, 0, 13}, {80, 14, 96, 24.4, 1.6}},
     {{}, {}, {}, {{-44, 14.0}, {70, 17.0}}}},
    // One that leans, and holds itself on the other side
    {0.20, 7.2, 2.2, -1,
     5, {{13, 17.2, 4.0, 0.84, 1.1, 12}, {-40, 20.0, 3.8, 0.74, 1.7, 16, 0.8}, {-84, 24.6, 4.4, 0.72, 1.9, 12, 1.4}, {72, 20.6, 4.0, 0.86, 0.9, -12}, {-118, 25.4, 3.3, 0.76, 1.5, 0, 0.6}},
     9, {{-38, 12, -20, 18.4, 2.1}, {-82, 14, -63, 22.6, 2.4}, {67, 12, 46, 19.4, 2.0}, {16, 11, 30, 17.8, 1.7}, {-62, 11, -56, 22.4, 1.5, 4.8}, {104, 9, 104, 23.8, 2.0}, {-12, 8, -8, 16.6, 1.4, 0, 14}, {42, 8, 38, 15.6, 1.3, 0, 13}, {-114, 14, -101, 24.4, 1.8}},
     {{}, {}, {}, {{-14, 12.5}}}},
    // One that stands on its roots: the ground below it has gone.
    {-0.05, 7.4, 0.6, 7.6,
     6, {{-9, 17.2, 3.7, 0.82, 1.1, 0, 2.6}, {38, 19.6, 3.3, 0.74, 1.4, -8, 3.2}, {-54, 21.0, 3.6, 0.78, 1.6, 8, 3.4}, {78, 23.6, 3.6, 0.74, 1.8, 0, 2.8}, {-87, 24.4, 3.4, 0.74, 1.8, -6, 2.6}, {-122, 25.6, 3.2, 0.78, 1.2, 0, 1.8}},
     8, {{34, 12, 18, 17.6, 1.8}, {-52, 13, -36, 19.8, 2.1}, {76, 14, 59, 21.6, 1.9}, {-85, 14, -70, 22.8, 1.9}, {13, 7, 14, 15.8, 1.3, 0, 10}, {-31, 7, -27, 17.0, 1.4, 0, 11}, {110, 9, 108, 24.4, 2.0}, {60, 8, 52, 17.0, 1.2, 0, 11}},
     {{}, {}, {}, {{55, 15.0}}}},
    // One whose ribs wind around it
    {0.04, 7.2, 2.4, -1,
     5, {{-15, 17.4, 4.0, 0.80, 1.4, 46}, {33, 18.6, 3.6, 0.80, 1.6, 42}, {80, 24.0, 4.0, 0.72, 1.8, 44}, {-66, 22.2, 4.0, 0.74, 2.0, 46}, {-112, 25.2, 3.4, 0.80, 1.4, 40}},
     9, {{77, 13, 58, 21.8, 2.2}, {-63, 13, -44, 20.4, 2.3}, {30, 11, 15, 17.8, 1.8}, {-108, 14, -90, 23.8, 1.9}, {-41, 10, -34, 20.4, 1.5, 4.4}, {108, 9, 106, 24.2, 2.1}, {9, 8, 6, 16.4, 1.3, 0, 13}, {55, 8, 47, 16.2, 1.3, 0, 14}, {-88, 9, -80, 16.4, 1.3, 0, 12}},
     {{}, {{-52, -8, 19}, {28, 62, 14}}, {}, {{4, 14.5}}}},
    // One with a burl on its side
    {-0.08, 7.6, 2.8, -1,
     5, {{4, 17.3, 4.3, 0.84, 0.8, -14}, {-50, 20.4, 4.0, 0.78, 1.4, 8}, {59, 21.2, 3.6, 0.76, 1.7, 8}, {97, 24.8, 3.6, 0.74, 1.6, 0}, {-101, 25.0, 3.6, 0.80, 1.6, -8}},
     8, {{57, 13, 38, 19.8, 2.1}, {-47, 12, -26, 18.6, 2.3}, {-98, 14, -79, 23.4, 2.0}, {93, 14, 78, 23.4, 1.8}, {-73, 9, -66, 16.8, 1.4, 0, 9}, {30, 8, 22, 16.6, 1.4, 0, 13}, {80, 11, 70, 22.6, 1.6, 4.2}, {10, 11, 17, 17.2, 2.0}},
     {{33, 9.0, 3.4}, {}, {{-33, 7.2, 2.9}, {-22, 10.2, 2.4}, {-39, 12.6, 1.9}}, {{-76, 15.0}}}},
};

}  // namespace beyond
