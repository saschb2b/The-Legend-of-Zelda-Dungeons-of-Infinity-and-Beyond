#include "view/door_carvings.h"

#include "view/door.h"

namespace beyond {

namespace {

constexpr Carving beam(const char* heights, Matter::Kind own, Matter::Kind other = Matter::kCrystal) {
    return {16, kBeamRows, Carving::kMirrored, heights, own, other, 0};
}
constexpr Carving posts(const char* heights, Matter::Kind own, Matter::Kind other = Matter::kGold) {
    return {16, kPostRows, Carving::kMirrored, heights, own, other, 0};
}

// --- Beams -----------------------------------------------------------------------------------------------------------

constexpr const char* kGems =
    "66666666"
    "66664333"
    "65DD53FF"
    "66666666";
constexpr const char* kArch =
    "33466666"
    "34663333"
    "46633333"
    "66655555";
constexpr const char* kScallops =
    "66666666"
    "56655665"
    "45543554"
    "33355335";
constexpr const char* kPanel =
    "66666666"
    "63333336"
    "53566436"
    "55555556";
constexpr const char* kLogs =
    "46666666"
    "65555555"
    "6.666666"
    "44333333";
constexpr const char* kHorns =
    "6666566F"
    "6665466F"
    "6654546F"
    "65446566";
constexpr const char* kPlain =
    "66666666"
    "66666666"
    "33333333"
    "55554445";
constexpr const char* kTimbers =
    "33466666"
    "34666666"
    "46655555"
    "66544444";
constexpr const char* kRocks =
    "56645655"
    "65645645"
    "56645554"
    "45543333";
constexpr const char* kSign =
    "55555537"
    "55555667"
    "54444677"
    "55555567";
// What is left of a wall that was blown up
constexpr const char* kBroken =
    "66666666"
    "65556556"
    "55446544"
    "55433333";

// --- Posts -----------------------------------------------------------------------------------------------------------

// Stones that are not quite the same
constexpr const char* kStones =
    "465....."
    "354....."
    "354....."
    "465....."
    "354....."
    "354....."
    "465....."
    "465.....";
constexpr const char* kStakes =
    "56......"
    "56......"
    "56......"
    "56......"
    "56......"
    "56......"
    "66......"
    "66......";
constexpr const char* kBoards =
    "5564...."
    "5664...."
    "5664...."
    "5664...."
    "5564...."
    "5664...."
    "5664...."
    "5665....";
constexpr const char* kRagged =
    "5664...."
    "465....."
    "654....."
    "56......"
    "56......"
    "455....."
    "5664...."
    "6675....";

// --- What closes the opening -----------------------------------------------------------------------------------------

constexpr const char* kDemon =
    "..444444"
    "..340455"
    "..340045"
    "..344005"
    "..345666"
    "..345566"
    "..344555"
    "..3.454.";
constexpr const char* kSkull =
    "..345555"
    "..456777"
    "..566666"
    "..570067"
    "..467006"
    "..355566"
    "..345555"
    "..3.4545";
// In a wall at a side one looks along them. There they are plain plates with a rim, and only their eyes are left of the drawing.
constexpr const char* kDemonAside =
    "..888888"
    "..85A555"
    "..85AA55"
    "..855AA5"
    "..855555"
    "..855555"
    "..855555"
    "..888888";
constexpr const char* kSkullAside =
    "..888888"
    "..855555"
    "..855555"
    "..85AA55"
    "..855AA5"
    "..855555"
    "..855555"
    "..888888";
// A heavy block in front of planks between two bands. Its front leans back, so that one sees the keyhole from above.
constexpr const char* kBolted =
    "..555555"
    "..3333GG"
    "..5555HH"
    "..3333II"
    "..3333JJ"
    "..3333JJ"
    "..333333"
    "..555555";
constexpr const char* kPlanked =
    "..555555"
    "..333333"
    "..555555"
    "..333333"
    "..333333"
    "..333333"
    "..333333"
    "..555555";
constexpr const char* kCrossed =
    "..3F3333"
    "..33F333"
    "..333FFF"
    "..333F33"
    "..333F33"
    "..333F33"
    "..33F3F3"
    "..3F33FF";

constexpr const char* kEyedPillar =
    "66666666"
    "66666666"
    "66666666"
    "66666666"
    "66666666"
    "46888864"
    "48999984"
    "48977984"
    "48988984"
    "66555556"
    "77666667"
    "58999985"
    "47888874"
    "77555557"
    "58999985"
    "46777764";
constexpr const char* kHeadBesideDoor =
    "777777777777"
    "777777777777"
    "777777777777"
    "777777777777"
    "777777777777"
    "566777788888"
    "5667EEE88888"
    "5677EEE88887"
    "56777EE99987"
    "566777788987"
    "456677788877"
    "445667778876"
    "444556677766"
    "334455666655"
    "233445555544"
    "222334444433";

struct Frame {
    Carving beam, posts;
};
constexpr Frame framed(const char* over, Matter::Kind matter, const char* beside = kStones) { return {beam(over, matter), posts(beside, matter)}; }
constexpr Frame kFrames[kFloorKinds] = {
    framed(kGems, Matter::kStone), framed(kArch, Matter::kStone), framed(kArch, Matter::kStone), framed(kScallops, Matter::kRough),
    framed(kPanel, Matter::kWet), framed(kLogs, Matter::kWood, kStakes), framed(kHorns, Matter::kStone), framed(kPlain, Matter::kStone),
    framed(kScallops, Matter::kGlaze), framed(kTimbers, Matter::kWood, kBoards), framed(kRocks, Matter::kRough), framed(kHorns, Matter::kMarble),
};
constexpr Frame kHoles[] = {framed(kBroken, Matter::kStone, kRagged), framed(kBroken, Matter::kRough, kRagged)};
constexpr Carving kSigns[] = {beam(kSign, Matter::kStone), beam(kSign, Matter::kGlaze), beam(kSign, Matter::kMarble)};
constexpr Carving plate(const char* heights) {
    return {16, kPostRows, Carving::kMirrored, heights, Matter::kMarble, Matter::kIron, 0, 0, false, Door::kWide / 2, 5};
}
constexpr Carving kShutters[2][2] = {{posts(kDemon, Matter::kIron), plate(kDemonAside)}, {posts(kSkull, Matter::kIron), plate(kSkullAside)}};
constexpr Carving kLock = {16, kPostRows, Carving::kMirrored, kBolted, Matter::kWood, Matter::kIron, 0, 0, true};
constexpr Carving kPlanks[] = {posts(kPlanked, Matter::kWood), posts(kCrossed, Matter::kWood, Matter::kWood)};
constexpr Carving kGuards[] = {{16, 16, Carving::kMirrored, kEyedPillar, Matter::kStone, Matter::kStone, 0, 4},
                               {24, 16, Carving::kMirrored, kHeadBesideDoor, Matter::kStone, Matter::kCrystal, 0, 4}};
constexpr int kCaves = 5, kTemple = 8, kFortress = 11;

const Frame& frame_of(int kind, DoorLook look) {
    const Matter::Kind own = kFrames[kind].posts.own;
    return look >= DoorLook::kBlown ? kHoles[own == Matter::kRough || own == Matter::kWood] : kFrames[kind];
}

}  // namespace

const Carving& door_beam(int kind, DoorLook look) {
    if (look == DoorLook::kExit) return kSigns[kind == kTemple ? 1 : kind == kFortress ? 2 : 0];
    return frame_of(kind, look).beam;
}

const Carving& door_posts(int kind, DoorLook look) { return frame_of(kind, look).posts; }

const Carving& door_shutter(int kind, bool aside) {
    constexpr bool kHasSkull[kFloorKinds] = {false, false, false, true, false, false, false, false, true, true, true, true};
    return kShutters[kHasSkull[kind]][aside];
}

const Carving& door_planks(int kind, bool north) { return kPlanks[kind == kCaves && north]; }

const Carving& door_lock(int kind, bool north) { return kind == kCaves && north ? kPlanks[1] : kLock; }

const Carving& gate_guard(bool is_head) { return kGuards[is_head]; }

}  // namespace beyond
