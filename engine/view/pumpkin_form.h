// The form of the pumpkins that stand in the place of pots at the end of October (pumpkins.h): how high and wide each of them is, its ribs, and the face that somebody has cut
// into it. Whoever draws one takes it from here, and whoever breaks one (pumpkin_shards.h).
#pragma once

#include <vector>

#include "view/paint_box.h"
#include "view/vector.h"

namespace beyond {

struct PumpkinForm {
    double wide, high;               // half its size
    int ribs;
    PaintBox::Colour skin, groove;
    double light;
    double bends;                    // where its stalk leans to

    static constexpr int kKinds = 4;
    static const PumpkinForm& of(int which);
    static double turned_of(int which);          // where its face looks to, from the south
    static constexpr double kX = 8, kY = -3.9;   // The middle of its foot is there, from the left end of a pot's picture and from the row of its foot.
    static constexpr double kLeansBack = 0.30;   // so that one sees its face from above
    static constexpr double kFaceHigh = 0.42;    // the middle of that over the widest part, as an angle
    static constexpr double kLowest = -0.40;     // where it ends below, of half a circle
    double middle() const { return high * 0.96; }  // so high over its foot it is widest, and it leans back around that

    // So far around it from the east over the south (half of pi) and so far up from its widest part, `over` its skin
    Vector on(double around, double up, double over, double turned) const;
    // The heights of its rows of faces, as parts of half a circle. One is where it is widest, and one where its outline is below, as it leans back.
    static std::vector<double> rows_of(bool fine);

    // What is cut out, from its left end to its right one: where that place is, and its upper and its lower edge. In pixels from the middle of the face, up and to the right
    struct Cut {
        double at, top, foot;
    };
    using Hole = std::vector<Cut>;
    static std::vector<Hole> face_of(int which, bool fine);
    static constexpr double kAtOnce = 0.06;      // Two cuts that are nearer than that are one edge straight up, as at the side of a tooth.
    double up_of(double above) const { return kFaceHigh + above / high * 0.95; }  // of a place in its face
};

}  // namespace beyond
