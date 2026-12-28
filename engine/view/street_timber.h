// The timbers of the town in the mines (mines_street.h): beams that lie, posts that stand, and boards. All of them have sharp edges that are a little worn, and only the
// sides that somebody sees from the room.
//
// Along a street x goes to the right, y out of the wall and z up from its planks. Plain data in and out.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/modeller.h"
#include "view/paint_box.h"

namespace beyond {

class StreetTimber {
public:
    using Paint = Modeller::Paint;
    // From its left to its right, from its foot to its head, and from the wall to its front
    struct Size {
        double left, right, low, high, back, out;
    };
    enum Ends : uint8_t { kNoEnd, kLeftEnd, kRightEnd, kBothEnds };  // of a beam, those that one sees

    StreetTimber(const ModelSpace& space, bool fine, std::vector<Corner>& to) : space_(space), model_(space, fine, to), to_(to) {}

    bool is_fine() const { return model_.is_fine(); }
    Modeller& model() { return model_; }
    std::vector<Corner>& corners() { return to_; }
    Vector place(const Vector& at) const { return space_.place(at); }  // in the room,
    Vector way(const Vector& along) const { return space_.right * along.x + space_.down * along.y + space_.out * along.z; }  // and a way there
    double above(const Corner& corner) const { return static_cast<double>(corner.z) - space_.corner.z; }
    Vector on_street(const Corner& corner) const {  // where that is, as `place` counts
        const Vector there = Vector{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)} - space_.corner;
        return {dot(there, space_.right), dot(there, space_.down), dot(there, space_.out)};
    }
    // For what stands at an angle to the street: x begins at that place on it and goes along that way.
    StreetTimber turned(const Vector& at, const Vector& right) const {
        ModelSpace space = space_;
        space.corner = place(at);
        space.right = way(right);
        space.down = way({-right.y, right.x, 0});
        return StreetTimber(space, is_fine(), to_);
    }

    static Paint wood(PaintBox::Colour colour, double light, Modeller::Fibres fibres);

    void sheet(double left, double right, double low, double high, double out, const Paint& paint, int columns = 1);
    void floor(double left, double right, double back, double before, double high, const Paint& paint, int columns = 1);
    void side(double x, double low, double high, double back, double out, bool faces_right, const Paint& paint);
    void beam(const Size& size, const Paint& paint, Ends ends = kBothEnds);
    void post(const Size& size, const Paint& paint);

private:
    ModelSpace space_;
    Modeller model_;
    std::vector<Corner>& to_;
};

}  // namespace beyond
