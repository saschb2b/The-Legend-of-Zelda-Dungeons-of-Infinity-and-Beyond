// The pictures of clay pots: a potter dipped each into glaze, down to the end of a belt of pale slip that he had brushed round it and that ran down in short
// tongues. Below that the clay is raw. A floor has twelve of them, side by side, and every pot of it shows one, turned to some side (pot_form.h).
//
// A picture is the wall itself, laid flat: once around the pot from left to right, and from its foot at the top edge over its lip and down into it. So a
// piece of a broken pot shows the same places of it as before. Below lie two strips for such pieces: their inner side, into which light falls now, and their edges.
//
// Beside each lies its skin, like those of the game's pictures (skin_shaders.h). Raw clay lies deep in it, so nothing shines there.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <memory>

#include "view/pot_form.h"

namespace beyond {

class PotPaint {
public:
    // The fine ones have four texels for a pixel of the game, and the others two.
    PotPaint(int floor, bool fine);

    // Of one picture, in texels
    int wide() const { return kWide / coarse_; }
    int tall() const { return kTall / coarse_; }
    // `stride` texels lie between two rows. Red is in the lowest byte.
    void paint(int number, uint32_t* colours, uint32_t* skin, int stride) const;

    // Where they lie together, and how large that is
    static constexpr int kColumns = 4, kRows = PotKind::kKinds / kColumns;
    struct Place {
        double u, v;
    };
    // Places count in thirds of the fine texels, as the skins of the game's pictures do. `angle` runs around the pot from 0 to 1.
    static constexpr double kUnit = 3;
    // The strips of its outside and its inside meet in its mouth. What lies there belongs to the one that is asked for.
    static Place wall(int number, double angle, double way, bool inside);
    static Place wall(int number, double angle, double way) { return wall(number, angle, way, way > kOutsideEnds); }
    static Place broken(int number, double along, double deep);  // `along` it in pixels, and from 0 at its outer edge to 1 at its inner one

    static constexpr double kOutsideEnds = PotLine::kMouth + 0.76;  // The rows of the outside go on into the mouth.
    static constexpr int kMargin = 2, kGoesOn = 14;  // Behind its right end the picture begins once more, for what lies across that.
    static constexpr int kAround = 128, kOutside = 66, kInside = 14, kBroken = 6;  // texels of the fine ones: around the pot, and the rows of its parts
    static constexpr int kWide = kMargin + kAround + kGoesOn, kTall = kOutside + 2 * kInside + kBroken + 7 * kMargin;
    static constexpr double kMostAround = static_cast<double>(kGoesOn - kMargin) / kAround;  // so far past 1 an angle may go
    static constexpr double kOpened = (kInside + 2 * kMargin) / kUnit;  // So much further down lies what one sees of the inside of a pot that is open.

private:
    struct Own;
    struct Column;
    struct Clay;
    static double below_slip(const Column& column, double way);
    Clay clay_at(const Own& own, const Column& column, double way) const;
    Clay inside_at(const Own& own, const Column& column, double way) const;
    Clay broken_at(const Own& own, double along, double deep) const;
    void touch(const Own& own, const Column& column, double way, Clay& clay) const;

    const int floor_, coarse_;
};

}  // namespace beyond
