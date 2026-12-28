// What people cook and eat (meals.h), built from shapes: what it lies in, the sauce, what sticks out of that, bread, cake, and what one eats with.
//
// A sauce is flat and lies below the rim, and what is in it stands out as a dome without an underside. Whatever lies in the south comes later, as the
// eye of the game needs it (modeller.h). Small pieces are nets of four sides that are pressed into a round, so they have no star of thin faces in
// their middle.
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include <initializer_list>

#include "view/modeller.h"
#include "view/paint_box.h"

namespace beyond::food {

// Only crust and yolk have colours of their own in the paint box. For everything else it has one that comes close.
namespace tone {
constexpr PaintBox::Colour kCrust = PaintBox::kCrust, kBaked = PaintBox::kHotGlow, kCrumb = PaintBox::kPine, kSponge = PaintBox::kFlesh, kIcing = PaintBox::kLinen, kBerry = PaintBox::kCarmine;
constexpr PaintBox::Colour kGravy = PaintBox::kPumpkinShade, kBroth = PaintBox::kPalePumpkin, kTomato = PaintBox::kScarlet, kCream = PaintBox::kCreamStone, kTea = PaintBox::kPalePumpkin;
constexpr PaintBox::Colour kCarrot = PaintBox::kPumpkin, kCarrotSkin = PaintBox::kDeepPumpkin, kCarrotCore = PaintBox::kPalePumpkin, kPotato = PaintBox::kFlesh, kBean = PaintBox::kOldCopper, kCorn = PaintBox::kYolk;
constexpr PaintBox::Colour kGreen = PaintBox::kLeaf, kDarkGreen = PaintBox::kForest, kOnion = PaintBox::kPine, kPepper = PaintBox::kCarmine, kMushroom = PaintBox::kCrust, kSaffron = PaintBox::kYolk;
constexpr PaintBox::Colour kRoast = PaintBox::kHotGlow, kSeared = PaintBox::kDullGlow, kSausage = PaintBox::kDeepPumpkin, kBacon = PaintBox::kMeat, kHam = PaintBox::kBlush, kFat = PaintBox::kPine, kRind = PaintBox::kOchre;
constexpr PaintBox::Colour kYolk = PaintBox::kYolk, kEggWhite = PaintBox::kLinen;
constexpr PaintBox::Colour kPaleClay = PaintBox::kHoney;  // of dishes
}  // namespace tone

// What something lies in: its middle, as high as the sauce, and how far that reaches. From north to south it is `flat` times as wide.
struct Vessel {
    Vector middle;
    double radius = 1, flat = 1;
    Vector at(double x, double y, double up = 0) const { return {middle.x + x * radius, middle.y + y * radius * flat, middle.z + up}; }
};

struct Ware {
    Modeller::Paint outside, rim, inside;
};
Vessel add_bowl(Modeller& to, const Vector& foot, double radius, double high, const Ware& ware, double flat = 1);
// Its flat is `wide` times as wide as all of it. What stands on it hides a round of that, but for the piece from one angle to another, as the hands of a clock
// go from the east.
struct Flat {
    double wide = 0.68, hidden = 0, from = 0, till = 0;
};
Vessel add_plate(Modeller& to, const Vector& foot, double radius, const Ware& ware, double flat = 1, const Flat& on = {});
Vessel add_cup(Modeller& to, const Vector& foot, double radius, double high, const Ware& ware, const Dot& ear);

// `turn` is where it pours to.
void add_teapot(Modeller& to, const Vector& foot, double radius, double turn, const Ware& ware);

void add_sauce(Modeller& to, const Vessel& in, PaintBox::Colour colour, double light = 1);
void add_eyes(Modeller& to, const Vessel& in, PaintBox::Colour colour, std::initializer_list<Dot> places);  // drops of fat on a clear broth
void add_swirl(Modeller& to, const Vessel& in, double wide, const Modeller::Paint& paint);                   // of honey, by somebody who turned the bowl
void add_rice(Modeller& to, const Vessel& in, PaintBox::Colour colour);                                      // a flat heap of grains

// What is in it. Its place counts from the middle, and 1 is the rim. `turn` is where it points to, as the hands of a clock go, and 0 is the east.
enum class Kind : uint8_t { kMeat, kPotato, kCarrot, kBean, kPea, kCorn, kChickpea, kLeaf, kHerbs, kOnion, kPepper, kSausage, kMushroom, kEgg, kBacon };
struct Morsel {
    Kind kind;
    double x, y, turn = 0, size = 1;
};
void add_morsels(Modeller& to, const Vessel& in, std::initializer_list<Morsel> all);

// Half of something round, on `at`. With `box` it has more of a cube.
void add_lump(Modeller& to, const Vector& at, const Vector& size, double turn, double box, const Modeller::Paint& paint);
// A stick, a wire or a bone of few faces. It bends at its knots, and it is cut off at the ends that lie on nothing else.
enum class Ends : uint8_t { kBoth, kLast, kNone };
void add_stick(Modeller& to, std::initializer_list<Modeller::Knot> knots, const Modeller::Paint& paint, Ends closed = Ends::kBoth);
// A slice or a wedge: with upright sides, a flat top, and on that a rim as wide as `rim`. The outline goes around as the hands of a clock do and begins in the
// north, and a line from west to east crosses it only twice.
struct Skins {
    Modeller::Paint side, rim, face;
};
void add_cut(Modeller& to, const Outline& outline, const Dot& middle, double from, double till, double rim, const Skins& skins);
Outline turned(const Outline& outline, const Dot& to, double turn, double size = 1);  // around 0, 0, and there
Outline slice_of_loaf(double wide, double high, int dots);                            // with its foot in the south

// A loaf whose end has been cut off. It lies with that end to the south.
void add_loaf(Modeller& to, const Vector& at, double wide, double long_, double high, double turn);
void add_bread_slice(Modeller& to, const Vector& at, double turn, double size, bool bitten = false);
void add_pancake(Modeller& to, const Vector& at, double radius, double high);
void add_biscuit(Modeller& to, const Vector& at, double size, const Dot& bite = {99, 99});  // bitten there, as seen from its middle
void add_crumbs(Modeller& to, std::initializer_list<Vector> places, PaintBox::Colour colour);

// Two layers with something between them, icing, and berries on it. `from` and `till` say where pieces of it are gone.
struct Cake {
    PaintBox::Colour sponge, filling, icing, berry;
};
void add_cake(Modeller& to, const Vector& at, double radius, double high, double from, double till, const Cake& cake);
// Of these somebody has eaten up to `left` of their length.
void add_cake_slice(Modeller& to, const Vector& at, double long_, double high, double turn, double left, const Cake& cake);

// food_served.cpp. What has a turn points there.
void add_jug(Modeller& to, const Vector& foot, double radius, double high, const Modeller::Paint& clay, PaintBox::Colour milk);
void add_butter(Modeller& to, const Vector& at, double turn, double size = 1);
void add_drumstick(Modeller& to, const Vector& at, double turn, double size, bool eaten = false);
void add_cob(Modeller& to, const Vector& at, double turn, double size, double left);  // of maize. From its tip somebody has eaten all but `left` of it.
void add_fishbones(Modeller& to, const Vector& at, double turn, double size);
void add_cheese(Modeller& to, const Vector& at, double turn, double size);
void add_onion(Modeller& to, const Vector& at, double size, bool half);

// A cloth with a border. Its four corners are where `right` and `down` lead from its middle, forwards and backwards. It has soft folds, and `lift` is what stands
// out of the table below it.
void add_cloth(Modeller& to, const Vector& at, const Dot& right, const Dot& down, PaintBox::Colour colour, PaintBox::Colour border, double lift = 0);
// From where one eats with it to its other end
void add_spoon(Modeller& to, const Vector& from, const Vector& till, double wide, const Modeller::Paint& paint);
void add_fork(Modeller& to, const Vector& from, const Vector& till, double wide);

}  // namespace beyond::food
