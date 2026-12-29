// The body of a clay pot (pot_form.h). What one sees of it is painted by a shader of its own (painted_shaders.h).
#pragma once

#include <string>
#include <vector>

#include "view/paint_box.h"
#include "view/pot_form.h"
#include "view/shape_maker.h"

namespace beyond {

constexpr double kPotX = 8, kPotY = -3.9;  // its axis, from the left end of its picture in the game and from the row of its foot.
namespace ModelFiles { struct Model; }
bool check_pot(const ModelFiles::Model& model, std::string& reason);

// For faces in one colour of the paint box, wherever the picture of their body lies
ShapeMaker::Spot in_colour(const ShapeMaker& make, PaintBox::Colour colour);

// In such colours, a ring for each: for its shadow, for a floor that mirrors it, and for whoever has not that shader
void add_pot(ShapeMaker& make, const PotForm& form, bool fine);
void add_pot(const SolidPlace& place, const PotForm& form, bool fine, ShapeFaces& to);  // all of it, in order

// For that shader: a corner's u is how many eighths around it that is, and v the place on its line. All pots have the same, for it turns them itself (`Phase`). One sees its
// faces only from outside (Graphics::kOneSided). `eye` is the way to who looks at it, and then its faces are in order for a picture without depths: all that somebody can see who is as far
// from there as an angle with the sine `strays`. 0: all of them, for a picture with depths.
std::vector<Corner> paint_pot(const Vector& eye, double strays, bool fine);

}  // namespace beyond
