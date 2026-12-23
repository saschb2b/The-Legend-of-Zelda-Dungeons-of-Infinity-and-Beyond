// The moment in which Link opens a chest or holds up what he has found: the room steps back, light falls on him, and rays stand behind
// the find. How long it lasts is the game's own.
#pragma once

#include <vector>

#include "script/names.h"
#include "view/things.h"

namespace beyond {

class World;

class Moment {
public:
    explicit Moment(World& world);

    // Before a picture with these things in it.
    void update(const std::vector<Stand>& stands);
    void clear() { part_ = 0; }

    // From 0 to 1, first evenly and then softly at both ends.
    float part() const { return part_; }
    float strength() const { return part_ * part_ * (3 - 2 * part_); }
    double x() const { return x_; }  // where Link stands
    double y() const { return y_; }
    double z() const { return z_; }
    const Stand* find() const { return find_; }  // one of the stands, or nullptr

private:
    World& world_;
    const Name state_;
    const int link_, item_;
    float part_ = 0;
    double x_ = 0, y_ = 0, z_ = 0;
    const Stand* find_ = nullptr;
};

}  // namespace beyond
