// A piece of something long that lies on the floor, like a rail or a kerb: as if it ran along one line, whichever way it does.
#pragma once

#include "view/modeller.h"

namespace beyond {

class Along {
public:
    // Its middle line begins at `from` and goes from west to east if it is `across`, else from north to south.
    Along(Modeller& to, const Vector& from, bool across, double length) : to_(to), from_(from), across_(across), length_(length) {}

    double length() const { return length_; }
    bool is_across() const { return across_; }
    Modeller& to() { return to_; }
    // So far from its beginning, to the side of its middle line, and up
    Vector at(double along, double aside, double z) const {
        return from_ + (across_ ? Vector{along, aside, z} : Vector{aside, along, z});
    }
    void block(double from, double until, double half, double low, double high, double round, const Modeller::Paint& paint, double bulge = 0) {
        strip(from, until, -half, half, low, high, round, paint, bulge);
    }
    // One that is not in the middle
    void strip(double from, double until, double left, double right, double low, double high, double round, const Modeller::Paint& paint, double bulge = 0) {
        to_.block(at(from, left, low), at(until, right, high), round, paint, bulge);
    }
    void rod(double from, double until, double z, double thick, const Modeller::Paint& paint) { to_.rod({{at(from, 0, z), thick}, {at(until, 0, z), thick}}, paint); }

private:
    Modeller& to_;
    Vector from_;
    bool across_;
    double length_;
};

}  // namespace beyond
