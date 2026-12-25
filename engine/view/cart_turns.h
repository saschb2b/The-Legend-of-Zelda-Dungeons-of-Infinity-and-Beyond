// A cart of the mine at a switch. For two thirds of a second the game shows one picture of both, the cart and the dwarf who walks around it to push it the
// other way. Here the cart stays the body that it is, and he walks around that. So this knows where he is in each of those pictures, and how he looks.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

namespace beyond {

// He alone, cut out of a picture of the game where the cart hides nothing of him. The second one of each pair is the first one mirrored.
struct DwarfPose {
    const char* sprite;
    int picture, left, top, wide, tall;
};
constexpr int kPosesOfDwarf = 16;
extern const DwarfPose kDwarfPoses[kPosesOfDwarf];

struct CartStep {
    int pose, x, y;  // from the upper left corner of the cart to his
};
constexpr int kCartTurns = 8, kStepsOfTurn = 8;
extern const char* const kCartTurnSprites[kCartTurns];  // that picture has as many frames as he takes steps
CartStep cart_step(int turn, int step);

}  // namespace beyond
