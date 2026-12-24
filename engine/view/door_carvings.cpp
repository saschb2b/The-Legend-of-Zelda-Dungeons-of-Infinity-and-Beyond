#include "view/door_carvings.h"

namespace beyond {

namespace {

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

constexpr Carving kGuards[] = {{16, 16, Carving::kMirrored, kEyedPillar, Matter::kStone, Matter::kStone, 0, 4},
                               {24, 16, Carving::kMirrored, kHeadBesideDoor, Matter::kStone, Matter::kCrystal, 0, 4}};

}  // namespace

const Carving& gate_guard(bool is_head) { return kGuards[is_head]; }

}  // namespace beyond
