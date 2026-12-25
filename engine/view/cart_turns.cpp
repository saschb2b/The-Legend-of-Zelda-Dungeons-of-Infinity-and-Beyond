#include "view/cart_turns.h"

namespace beyond {

const DwarfPose kDwarfPoses[kPosesOfDwarf] = {
    // He walks to the south, to the side and to the north.
    {"sMineCartDirSwitch_DownToLeft", 6, 16, 9, 12, 16}, {"sMineCartDirSwitch_DownToRight", 6, 1, 9, 12, 16},
    {"sMineCartDirSwitch_DownToLeft", 7, 16, 10, 13, 16}, {"sMineCartDirSwitch_DownToRight", 7, 0, 10, 13, 16},
    {"sMineCartDirSwitch_LeftToDown", 1, 16, 12, 12, 16}, {"sMineCartDirSwitch_RightToDown", 1, 1, 12, 12, 16},
    // He bends down, seen from the front and from behind.
    {"sMineCartDirSwitch_DownToLeft", 5, 16, 6, 13, 17}, {"sMineCartDirSwitch_DownToRight", 5, 0, 6, 13, 17},
    {"sMineCartDirSwitch_LeftToDown", 2, 16, 12, 13, 14}, {"sMineCartDirSwitch_RightToDown", 2, 0, 12, 13, 14},
    // He pushes to the side and to the north,
    {"sMineCart_Dwarf_Left", 1, 0, 0, 12, 16}, {"sMineCart_Dwarf_Right", 1, 0, 0, 12, 16},
    {"sMineCart_Dwarf_Up", 0, 0, 0, 12, 16}, {"sMineCart_Dwarf_Up", 1, 0, 0, 12, 16},
    // and turns around.
    {"sMineCartDirSwitch_LeftToUp", 2, 16, 14, 13, 18}, {"sMineCartDirSwitch_RightToUp", 2, 0, 14, 13, 18},
};

// The second one of each pair is the first one mirrored here, too.
const char* const kCartTurnSprites[kCartTurns] = {
    "sMineCartDirSwitch_DownToLeft", "sMineCartDirSwitch_DownToRight", "sMineCartDirSwitch_LeftToDown", "sMineCartDirSwitch_RightToDown",
    "sMineCartDirSwitch_LeftToUp", "sMineCartDirSwitch_RightToUp", "sMineCartDirSwitch_UpToLeft", "sMineCartDirSwitch_UpToRight",
};

CartStep cart_step(int turn, int step) {
    constexpr int kCartWide = 16;
    constexpr CartStep kSteps[kCartTurns / 2][kStepsOfTurn] = {
        {{0, 4, -8}, {3, 5, -7}, {11, 8, -7}, {3, 11, -6}, {0, 14, -4}, {6, 16, -2}, {0, 16, 1}, {2, 16, 2}},
        {{2, 16, 2}, {4, 16, 1}, {8, 16, 1}, {5, 14, -2}, {2, 10, -3}, {10, 9, -4}, {2, 5, -5}, {0, 4, -8}},
        {{2, 16, 2}, {0, 16, 6}, {14, 16, 6}, {1, 14, 9}, {2, 10, 9}, {10, 9, 10}, {2, 5, 11}, {12, 4, 9}},
        {{12, 4, 11}, {3, 5, 11}, {11, 8, 11}, {3, 10, 11}, {4, 14, 10}, {8, 16, 9}, {5, 16, 5}, {2, 16, 3}},
    };
    const CartStep& at = kSteps[turn / 2][step];
    return turn % 2 == 0 ? at : CartStep{at.pose ^ 1, kCartWide - at.x - kDwarfPoses[at.pose].wide, at.y};
}

}  // namespace beyond
