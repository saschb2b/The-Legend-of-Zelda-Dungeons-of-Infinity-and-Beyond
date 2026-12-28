// What water shows to an eye that goes around the player. From above nearly all that is in the picture stands near some water. This eye is low: mostly there is
// no water before it, and else it sees there what stands beyond that, as far away as its own height allows. Nothing else has to be drawn upside down (mirror.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/cells.h"

namespace beyond {

// Where liquids lie on the floors of a room, in pieces of so many tiles each way at most
constexpr int kWaterPiece = 8;
std::vector<Rectangle> waters_of(const CellGrid& grid);

// Whether an eye may see something of a thing in this water, whose surface is so high. The thing rises up to `high` over that.
bool is_shown_in(const Rectangle& water, double surface, const TiltedCamera::Way& eye, const Rectangle& thing, double high);

// The same for all the water before an eye, on both floors, and for hundreds of things.
class WaterSight {
public:
    void begin(const TiltedCamera::Way& eye);
    void add(const Rectangle& water) { waters_.push_back(place_of(water)); }
    bool is_empty() const { return waters_.empty(); }
    bool shows(const Rectangle& thing, double high) const;  // over the upper floor

private:
    // Where a part of the floor lies for the eye: to which side, as an angle, half as wide as it is there, and how far away it begins and ends
    struct Place {
        double side, half, near, far;
    };
    Place place_of(const Rectangle& part) const;
    static bool meet(const Place& water, const Place& thing, double steep);
    friend bool is_shown_in(const Rectangle& water, double surface, const TiltedCamera::Way& eye, const Rectangle& thing, double high);

    TiltedCamera::Way eye_;
    std::vector<Place> waters_;
};

}  // namespace beyond
