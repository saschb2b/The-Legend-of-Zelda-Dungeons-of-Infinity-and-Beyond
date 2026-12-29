// Bodies for pots, blocks and the like, with rims, edges and curves that the boxes and balls of solids.h do not have. Their
// pictures lie on them so that from the camera each looks like the one that the game draws. The black line around that is left out.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/shape_maker.h"

namespace beyond {

enum class ThingShape : uint8_t { kNone, kPot, kSkull, kBlock, kPlate, kSpikes, kTorch, kSwitch, kOrb,
                                  kCartAlong, kCartAcross, kTent, kFirewood, kCabinet,
                                  kPokerCabinet, kClawMachine, kPopMachine, kPoolTable, kRoller, kStoreSign, kHouseDoor, kSign, kKeyBlock, kGemRock,
                                  kPinball, kRacer, kRacerSeat, kDanceStage, kBallRain, kRoundTable, kSmallTable, kStool, kPrizes, kFairyPost,
                                  kArcadePorch, kTelevision, kEye, kSnowmanGlobe, kTreeGlobe, kGlobeStand, kMedusa, kCannon, kBeamos, kBeamosEye, kGatePost, kRod,
                                  kKnob, kSwitchWall, kBellTower, kTowerBell, kTowerPuck, kCuccoRide, kCuccoWing, kBook,
                                  kPoolTablePlayed, kIceTable };
constexpr int kThingShapes = 56;

// Into how many pieces a quarter of a circle is cut, in the full quality and in the lighter ones.
constexpr int kFineShapes = 6, kCoarseShapes = 2;
constexpr double kPlateHigh = 2, kPlateY = -8.4;  // the plate of a pot (kPieceTable), and so far behind its foot is the middle of the pot on it

// Offset from the middle of the torch at floor level.
ShapeMaker::Vector torch_flame();

// The book on the pegged table is a separate object in the game.
void add_library_book(const SolidPlace& place, bool fine, ShapeFaces& to);

// Adds one whose picture stands at that place, in such a detail. For some it matters which frame of its sprite that is, and for the eye of a statue how far
// it has gone around (still_things.h). A roller has its own function, and so do the signs and doors of the village (village_signs.h).
void add_shape(ThingShape shape, const SolidPlace& place, int detail, ShapeFaces& to, int frame = 0);
// It has spikes and lies along the longer side of its picture. `turned` is from 0 to 1, for a quarter of a turn.
// Its picture has two frames.
void add_roller(double wide, double deep, double turned, int frame, const SolidPlace& place, int detail, ShapeFaces& to);

}  // namespace beyond
