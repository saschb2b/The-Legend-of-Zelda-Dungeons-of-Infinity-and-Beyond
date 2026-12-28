// Where the broken layers of Moldorm's tower are (storey_rock.h), what form each has, and the cleft between them. Between them are the veins, too (veins.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <array>
#include <optional>
#include <utility>
#include <vector>

#include "view/chance.h"
#include "view/upper_storey.h"
#include "view/vector.h"

namespace beyond {

// What is alike in every room at the same place, and differs from one rock to the next
class RockLots {
public:
    RockLots(int seed, uint32_t dice) : seed_(seed), dice_(static_cast<int>(dice & 0xffff)) {}
    double operator()(int which) const { return chance(seed_, dice_, which); }
    double around(int which, double far) const { return ((*this)(which) * 2 - 1) * far; }

private:
    const int seed_, dice_;
};

// Both daylight and veins keep this far from the middle of the room, in pixels.
constexpr double kBesideAxis = 24;

// Where the rock is split. As far up as light falls into the room its outline is that of the light (RoomWindow::kCleft in openings.h): two pixels wide on the ledge, wider
// above that, and it winds. From there it goes on until nobody looks any more, and gets darker.
struct Cleft {
    static constexpr double kFoot = 2, kTop = 140;  // over the ledge
    double at = 0, across = 0;                      // along its wall, and the face of that
    static double top_of_light();                   // over the ledge
    std::pair<double, double> edges(double up) const;  // in the room, so high over the ledge
    static double light(double up);                 // how much of it is left there, from 0 to 1
};
// There is one in a room, in its longest wall in the north, and by lot more to the left or more to the right in that. It knows nothing of what is in the room.
std::optional<Cleft> find_cleft(const StoreySite& site);
std::optional<Cleft> cleft_in(const StoreySite& site, const UpperStorey::Run& run);  // if it is in this wall

// One of these rocks: a block with a broken rim and a wide foot.
struct Fang {
    static constexpr double kBack = -1.4;  // behind the face of the wall: the dark behind all of them
    double from = 0, to = 0;   // along the wall
    double top = 0, foot = 0;  // over the crown of the wall below: its top, and its foot
    double out = 0;            // how far the tip of its top stands out. None comes as far in as the foot of the wall below
    double slant = 0;          // by so much more its top is higher at its right end than in its middle
    bool missing = false;      // One looks into the dark there, or into the cleft.
    int beside = 0;            // The cleft is to the right of it (1) or to the left (-1): there it has cold light, and snow lies on it.
    int seed = 0;
};
struct FangRow {
    static constexpr double kMostOut = 9;
    double low = 0, high = 0;  // where it begins and ends. Its rocks hang down below that
    std::vector<Fang> fangs;   // side by side, from the north or the west on,
    std::vector<Fang> behind;  // and smaller ones in some of the gaps between them
};
std::vector<FangRow> lay_fangs(const StoreySite& site, const UpperStorey::Run& run);

}  // namespace beyond
