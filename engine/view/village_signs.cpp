#include "view/village_signs.h"


#include "view/all_around.h"
#include "view/model_files.h"
#include "view/houses.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/solids.h"

namespace beyond {

void add_store_sign(Modeller& to, int frame) { ModelFiles::put(to, ModelFiles::kSign, frame); }

void add_store_sign_on(const Modeller& roof, int frame) {
    // The boards stand on the roof. Their raised pictures come forward along the line of sight,
    // keeping the loop of the book, the shield squares and the ring of the bottle in register.
    constexpr double kLine = -5.7;
    // From the lane the hilt of the smith's sword must clear the beam at the foot of the roof.
    const bool smith = AllAround::is_on() && frame == 1;
    const double rise = smith ? 0.94 : AllAround::is_on() ? 1.1 : kPropRise;
    const double high = smith ? 26.4 : 34 * rise / kPropRise;
    Modeller board = roof.laid({0, kLine, high}, {0, 0, -rise}, AllAround::is_on() ? Vector{0, 0.75, 0} : Modeller::kViewer * 0.64);
    Modeller posts = roof.upright({0, kLine, 0});
    for (const double x : {7.0, 23.0}) posts.rod({{{x, 0, 0}, 0.7}, {{x, 12 * rise - high, 0}, 0.7}}, painted(PaintBox::kSoot, Matter::kIron, 1, 0.8));
    if (frame == 0 || frame == 7) {
        Modeller carving = board.lit_as(roof.leaning({}, 0.88));
        add_store_sign(carving, frame);
    } else {
        add_store_sign(board, frame);
    }
}

void add_village_thing(ThingShape shape, int frame, bool fine, ShapeFaces& to, bool lit, double door_size) {
    ModelSpace space = space_on_floor(0, 0, 0, 0, 0);
    if (shape == ThingShape::kStoreSign) space.light = 0.78;
    Modeller maker(space, fine, to.seen);
    if (shape == ThingShape::kStoreSign) add_store_sign_on(maker, frame);
    if (shape == ThingShape::kHouseDoor) add_house_door(maker, frame, lit, door_size);
}

}  // namespace beyond
