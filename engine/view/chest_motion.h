// How a chest opens. First its hasp springs up from the staple. Then the lid goes: it is heavy, so slowly at first, and falls onto its end, from where it comes back a
// little. The hasp hangs from its front edge and swings until it is calm, and the handles at the sides rattle when the lid arrives. The lid of a present is of paper: it
// flies open at once, and nothing hangs on it.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/chest.h"
#include "view/turn.h"

namespace beyond {

struct ChestPose {
    double lid = 0;  // How far it has turned, in radians: 0 shut, open_of(kind) open.
    // Its irons, from where they hang when all is calm: the end of the hasp so far to the front, and that of the handle in the west and in the east away from the box
    double hasp = 0, handles[2] = {0, 0};
    bool is_calm() const { return hasp == 0 && handles[0] == 0 && handles[1] == 0; }
};

constexpr int kChestCalm = 224;  // So many steps after the game has opened it nothing of it moves any more.

// How it is so many steps after that. Before it is shut, and from kChestCalm on it is open and hangs still.
ChestPose pose_of(const ChestKind& kind, double since);

// A chest is built for some ways that its lid can stand, because one sees other faces of it then, and in another order. From the nearest one of them the lid is turned around
// its hinge. 0: shut, kLids: open
constexpr int kLids = 10;
int lid_near(double part);  // the one for this part of its way
double part_of(int lid);    // that this one has gone

// Where a piece stands in such a pose, if it was built with a lid that is open by `built`, in radians: turned like this around the corner of the chest, and then moved.
struct ChestPlace {
    Turn turn;
    Vector moved;
};
ChestPlace place_in(const ChestPose& pose, double built, ChestPieces::Piece piece, const Vector* hinges);

}  // namespace beyond
