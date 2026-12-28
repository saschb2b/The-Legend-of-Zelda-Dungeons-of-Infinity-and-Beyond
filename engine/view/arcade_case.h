// What the machines with a screen have in common (arcade_machines.h, arcade_pub.h): two boards that hold everything between them, a lid, a sign with a
// light in it, a thick screen in a black frame, and the author's paint.
#pragma once

#include "view/arcade_joinery.h"
#include "view/matter.h"

namespace beyond::arcade_case {

using Paint = Joinery::Paint;
using Picture = Joinery::Picture;
constexpr Matter::Kind kGlaze = Matter::kGlaze, kFire = Matter::kFire, kClay = Matter::kClay, kSteel = Matter::kSteel, kGold = Matter::kGold, kGlass = Matter::kGlass;

int scene_of(const Joinery& make);  // ArcadeScenes::Scene
int look_of(const Joinery& make);   // of sArcadeFront, and one more for the moth

// The colour of one pixel of the flat picture
constexpr Paint pixel(double column, double row, Matter::Kind matter = kGlaze, double light = 1, double foot = 0.75) { return {column, row, matter, light, foot, 0}; }
Paint running(const Picture& picture);
Paint brass();
Paint steel(double light = 1);
Paint black();

// Everything that stands upright here is held by two boards. They are cut out along the same line.
struct Case {
    Side fine, rough;
    double left, right, thick, back;

    const Side& line(const Joinery& make) const { return make.fine() ? fine : rough; }
    double inner_left() const { return left + thick; }
    double inner_right() const { return right - thick; }
    double wide() const { return right - left - 2 * thick; }  // between them
    void boards(Joinery& make, const Paint& paint) const;
    void begin(Joinery& make, const Paint& paint) const;  // these, and their shade on the floor
    void end(Joinery& make, const Paint& paint) const;
};

// The lid of a machine in its colour, and below that a lip of grey metal, whose front edge is there. Their round ends lie within the posts.
void add_lid(Joinery& make, const Case& around, const Dot& lip, double high, const Paint& lid);
// A glass sign with a light in it, which leans back so far that one can read it from above
Modeller add_sign(Joinery& make, const Case& around, const Dot& top, const Dot& foot, const Picture& picture, const Paint& frame);
// A thick screen deep in a black frame. It shows this part of the picture, or a game (arcade_scenes.h).
Modeller add_screen(Joinery& make, const Case& around, const Dot& over, const Dot& under, const Picture& part, double aside, double above, double bulge);
// A face with these corners: the upper ones from the left to the right, then the lower ones
void add_face(Modeller& to, const Vector& a, const Vector& b, const Vector& c, const Vector& d, const Paint& paint);
// The author's paint below the buttons: this part of the picture, or the finer one
void add_strip(Joinery& make, const Case& around, const Dot& top, const Dot& foot, const Picture& part, int look);

}  // namespace beyond::arcade_case
